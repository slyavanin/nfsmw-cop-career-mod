#include "pursuit/pursuit_component.hpp"

#include "audio/audio_component.hpp"
#include "backup/backup_component.hpp"
#include "career/career_component.hpp"
#include "core/calling_conventions.hpp"
#include "core/code_patch.hpp"
#include "core/constants/core_constants.hpp"
#include "core/constants/numeric_constants.hpp"
#include "core/constants/platform_constants.hpp"
#include "core/game_memory.hpp"
#include "core/logger.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/constants/hud_constants.hpp"
#include "hud/hud_component.hpp"
#include "nfs/cop_manager.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/race_status.hpp"
#include "nfs/sound_ai.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/constants/pursuit_constants.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/targeting_component.hpp"
#include "race/race_component.hpp"
#include "runtime/police_player_lifecycle.hpp"
#include "runtime/types/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace cpa::runtime {

using cpa::nfs::IPursuitView;
using cpa::nfs::SoundAiFacade;
using cpa::nfs::CAICopManager;
using cpa::nfs::IVehicleAIView;
using cpa::nfs::GRaceStatusView;
using cpa::nfs::ISimableView;
using cpa::nfs::IVehicleView;

using namespace cpa::hooks;

PursuitComponent::PursuitComponent(
        void (*log)(const char*),
        const SPoliceConfiguration& config,
        const SPoliceHookState& hooks,
        AudioComponent& audio,
        BackupComponent& backup,
        CareerComponent& career,
        HudComponent& hud,
        RaceComponent& race,
        TargetingComponent& targeting)
    : m_log(log),
      m_config(config),
      m_hooks(hooks),
      m_audioComponent(audio),
      m_backupComponent(backup),
      m_careerComponent(career),
      m_hudComponent(hud),
      m_raceComponent(race),
      m_targetingComponent(targeting),
      m_player(log) {}

void PursuitComponent::SynchronizePlayerPursuitSight() {
    void* pursuit = m_pursuit.NativePursuit();
    if (!m_player.GetPursuitAI().inPursuit ||
        !IPursuitView(pursuit).IsValid()) {
        return;
    }

    const bool playerObservation =
        m_player.GetPursuitAI().canSeeTarget;
    const IPursuitView nativePursuit(pursuit);
    const bool nativeObservation =
        nativePursuit.IsPerpInSight();
    if (!playerObservation && !nativeObservation) {
        return;
    }

    // A normal AICop contributes its perception to this aggregate byte.
    // The player uses PlayerCar physics, so the stock AIPursuit update takes
    // a special local-player branch and never contributes that observation.
    // Mirror the complete positive-observation transaction. OnTask derives
    // mIsPerpInSight from mTimeSinceAnyCopSawPerp every tick, so writing
    // only the aggregate byte is immediately undone by native code.
    if (playerObservation &&
        !nativePursuit.ReportPerpSighted()) {
        return;
    }
    const bool restoredActiveChase =
        nativePursuit.RestoreActiveChaseFromPlayerSight();
    if (!m_player.GetDiagnostics().m_bPursuitSightSynchronized) {
        m_log(
            "police-player target visibility synchronized with AIPursuit");
        m_player.GetDiagnostics().m_bPursuitSightSynchronized = true;
    }
    if (restoredActiveChase) {
        m_log(
            "police-player sight restored native pursuit from cooldown to active chase");
    }
}

void PursuitComponent::LogPlayerPursuitTelemetry(DWORD now) {
    if (static_cast<LONG>(
            m_hudComponent.Hud().GetState().m_dwNextTelemetry - now) > 0) {
        return;
    }
    m_hudComponent.Hud().GetState().m_dwNextTelemetry =
        now + kPursuitTelemetryRefreshMs;

    void* pursuit = m_pursuit.NativePursuit();
    int vehicles = -1;
    int participants = -1;
    int sight = -1;
    int cooldown = -1;
    int cooldownRemainingMs = -1;
    int pursuitState = -1;
    int perpBusted = -1;
    int canShowBusted = -1;
    int arrestProgressPermille = -1;
    int liveCopCount = -1;
    int dispatchedHudCount = -1;
    int backupCountdownMs = -1;
    int managerRosterCount = -1;
    int managerActiveCount = -1;
    int managerMaximumCount = -1;
    int managerSupportRequest = -1;
    int soundPursuitState = -1;
    int soundNearestCopDecimeters = -1;
    int soundObservationCount = -1;
    int soundPerpSpeedMph = -1;
    void* soundAi = nullptr;
    void* managerSupportPursuit = nullptr;
    const CAICopManager manager(CopManager());
    managerActiveCount = manager.GetActivePoliceCount();
    managerMaximumCount = manager.GetMaximumPoliceCount();
    managerSupportRequest = manager.GetSupportRequestCount();
    managerSupportPursuit = manager.GetSupportRequestPursuit();
    ReadCopManagerPoliceRoster(
        manager.GetNativeObject(), nullptr, nullptr,
        &managerRosterCount);
    const bool rosterContainsPlayer =
        IsVehicleInCopManagerPoliceRoster(
            manager.GetNativeObject(),
            m_pursuit.RegisteredVehicle(),
            nullptr);
    const auto soundState = SoundAiFacade().ReadRuntimeState(
        m_player.GetSoundRegistration().Activity());
    if (soundState.readable &&
        cpa::GameMemory::IsReadable(
            soundState.primary,
            game::layout::SoundAiPursuitState +
                sizeof(int))) {
        soundAi = soundState.primary;
        soundPursuitState = soundState.pursuitState;
        soundNearestCopDecimeters = static_cast<int>(
            game::Field<float>(
                soundAi,
                game::layout::SoundAiNearestCopDistance) *
            kDiagnosticDecimetersPerMeter);
        soundObservationCount = game::Field<std::uint16_t>(
            soundAi,
            game::layout::SoundAiCopObservationCount);
        soundPerpSpeedMph = static_cast<int>(
            game::Field<float>(
                soundAi,
                game::layout::SoundAiPerpSpeedMph));
    }
    void* nativeTarget = nullptr;
    if (IPursuitView(pursuit).IsValid()) {
        if (cpa::GameMemory::IsReadable(
                pursuit,
                game::layout::PursuitNativePoliceCount +
                    sizeof(int))) {
            vehicles = IPursuitView(pursuit).GetNumCops();
            participants = game::Field<int>(
                pursuit,
                game::layout::PursuitNativePoliceCount);
            cooldownRemainingMs = static_cast<int>(
                game::Field<float>(
                    pursuit,
                    game::layout::
                        PursuitCooldownSecondsRemaining) *
                kDiagnosticFractionScale);
            pursuitState = static_cast<int>(
                IPursuitView(pursuit).GetPursuitStatus());
        }
        if (cpa::GameMemory::IsReadable(
                pursuit,
                game::layout::PursuitPerpInSight +
                    sizeof(std::uint8_t))) {
            sight = game::Field<std::uint8_t>(
                pursuit,
                game::layout::PursuitPerpInSight)
                    ? 1
                    : 0;
            cooldown =
                IPursuitView(pursuit).IsInCooldown() ? 1 : 0;
            perpBusted =
                IPursuitView(pursuit).IsPerpBusted() ? 1 : 0;
        }
        nativeTarget =
            nfs::AITargetView(IPursuitView(pursuit).GetTarget().GetNativeObject()).GetSimable();
        canShowBusted =
            IPursuitView(pursuit).PursuitMeterCanShowBusted() ? 1 : 0;
        arrestProgressPermille = static_cast<int>(
            IPursuitView(pursuit).GetArrestProgress() * kDiagnosticFractionScale);
        liveCopCount = IPursuitView(pursuit).GetNumCops();
        dispatchedHudCount =
            IPursuitView(pursuit).GetNumCopsRemainingInWave();
        backupCountdownMs = static_cast<int>(
            m_backupComponent.BackupCountdownSeconds(
                pursuit, now) * kDiagnosticFractionScale);
    }

    static constexpr std::size_t kLineCapacity = 896;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "pursuit memory: pursuit=%p target=%p focus=%p "
        "vehicles=%ld participants=%ld sight=%ld cooldown=%ld "
        "cooldownRemainingMs=%ld state=%ld perpBusted=%ld "
        "liveCops=%ld dispatchedHud=%ld backupCountdownMs=%ld "
        "adapterPursuit=%ld "
        "canSee=%ld engaged=%ld bustAllowed=%ld "
        "arrestProgressPermille=%ld managerRoster=%ld "
        "managerActive=%ld managerMaximum=%ld "
        "managerSupport=%ld/%p "
        "sound=%p soundState=%ld nearestCopDm=%ld "
        "observations=%ld perpSpeedMph=%ld "
        "rosterContainsPlayer=%ld "
        "minimapPass=%ld",
        pursuit, nativeTarget, m_pursuit.FocusTarget(),
        vehicles, participants, sight, cooldown,
        cooldownRemainingMs, pursuitState, perpBusted,
        liveCopCount, dispatchedHudCount,
        backupCountdownMs,
        m_player.GetPursuitAI().inPursuit ? 1 : 0,
        m_player.GetPursuitAI().canSeeTarget ? 1 : 0,
        m_player.GetPursuitAI().withinEngagementRadius ? 1 : 0,
        canShowBusted, arrestProgressPermille,
        managerRosterCount,
        managerActiveCount, managerMaximumCount,
        managerSupportRequest, managerSupportPursuit,
        soundAi, soundPursuitState,
        soundNearestCopDecimeters,
        soundObservationCount, soundPerpSpeedMph,
        rosterContainsPlayer ? 1 : 0,
        m_hudComponent.State().m_bInsideMinimapTick ? 1 : 0);
    m_log(line);
}

void PursuitComponent::DetachPlayerFromPursuit(
        bool preserveTargetSwitch) {
    m_player.GetPursuitAI().SetNativePursuitRetention(false);
    if (!preserveTargetSwitch) {
        m_pursuit.GetTargetSelector().CancelSwitch();
    }
    void* pursuit = m_pursuit.NativePursuit();
    void* playerVehicle =
        cpa::GameMemory::IsReadable(m_pursuit.RegisteredVehicle())
            ? m_pursuit.RegisteredVehicle()
            : m_player.GetVehicle();
    void* playerAi =
        cpa::GameMemory::IsReadable(playerVehicle)
            ? IVehicleView(playerVehicle).GetAIVehiclePtr().GetNativeObject()
            : nullptr;
    if (IPursuitView(pursuit).IsValid()) {
        if (CAICopManager::Get().ClearSupportRequestIf(
                pursuit)) {
            m_log(
                "cancelled native reinforcement request "
                "before police-player pursuit detach");
        }
    }
    if (IPursuitView(pursuit).IsValid() &&
        cpa::GameMemory::IsReadable(playerVehicle)) {
        IPursuitView(pursuit).RemoveVehicle(playerVehicle);
    }
    if (cpa::GameMemory::IsReadable(
            playerAi,
            game::layout::VehicleAiPursuit +
                sizeof(void*)) &&
        game::Field<void*>(
            playerAi,
            game::layout::VehicleAiPursuit) == pursuit) {
        game::Field<void*>(
            playerAi,
            game::layout::VehicleAiPursuit) = nullptr;
    }
    if (m_pursuit.PlayerTarget()) {
        Clear(m_pursuit.PlayerTarget());
    }
    m_pursuit.NativePursuit() = nullptr;
    m_pursuit.RegisteredVehicle() = nullptr;
    m_pursuit.GetSession().Reset();
    m_pursuit.NativeJoinFailed() = false;
    m_pursuit.JoinFailureUntil() = 0;
    m_player.GetPursuitAI().EndPursuit();
    m_player.GetDiagnostics().m_bPursuitSightSynchronized = false;
    if (pursuit) {
        m_log("police player detached from AI racer pursuit");
    }
}

void PursuitComponent::Acquire(void* target, void* simable) {
    nfs::AITargetView(target).Acquire(simable);
}

void PursuitComponent::Clear(void* target) {
    nfs::AITargetView(target).Clear();
}

void* PursuitComponent::PlayerSimable() {
    const auto getPlayer = reinterpret_cast<GetGameElementFn>(
        cpa::GameMemory::Rebase(game::address::function::GetPlayerGameElement));
    return getPlayer ? getPlayer(0) : nullptr;
}

bool PursuitComponent::PolicePlayerDrivingSessionActive() {
    return GRaceStatusView::Get().
        IsDrivingSessionActive();
}

bool PursuitComponent::PoliceRuntimeHooksActive() {
    return InterlockedCompareExchange(
               &m_pursuitState.m_bPoliceRuntimeActive, 0L, 0L) != 0 &&
        m_lifecycle.IsRuntimeActive() &&
        PolicePlayerDrivingSessionActive();
}

void PursuitComponent::CancelOutgoingPolicePlayerPursuitRequest(
        void* manager) {
    void* pending = InterlockedExchangePointer(
        &m_pursuit.PendingVehicle(), nullptr);
    void* inFlight =
        m_pursuit.RequestInFlightVehicle();
    m_pursuit.RequestInFlightVehicle() = nullptr;

    const CAICopManager copManager(manager);
    if (!copManager.IsValid()) {
        return;
    }

    void* request =
        copManager.GetPursuitRequestVehicle();
    const bool requestBelongsToPlayer =
        request &&
        ((pending && request == pending) ||
         (inFlight && request == inFlight) ||
         (m_player.GetVehicle() &&
          request == m_player.GetVehicle()) ||
         (m_pursuit.RegisteredVehicle() &&
          request == m_pursuit.RegisteredVehicle()));
    if (requestBelongsToPlayer) {
        copManager.ClearPursuitRequestVehicleIf(
            request);
        m_log(
            "cancelled outgoing PlayerCar pursuit request "
            "before world transition");
    }
}

void PursuitComponent::CompletePoliceWorldTransitionCleanup() {
    if (InterlockedCompareExchange(
            &m_pursuitState.m_bTransitionCleanupComplete,
            1L, 0L) != 0) {
        return;
    }

    const bool hadSoundRegistration =
        m_player.GetSoundRegistration().IsRegistered();
    const bool hadPursuitRegistration =
        m_pursuit.NativePursuit() ||
        m_pursuit.RegisteredVehicle();

    // This method is called only after the stock AICopManager::Update has
    // returned. Mutating SoundAI's attachment/voice-actor containers while
    // that update is walking them can invalidate its iterator and crash.
    m_audioComponent.SynchronizePlayerSoundAiRegistration(
        nullptr, nullptr, false);
    if (hadPursuitRegistration) {
        DetachPlayerFromPursuit();
    }

    m_pursuit.GetRadio().Clear();
    m_pursuit.GetBullhorn().Clear();
    if (hadSoundRegistration ||
        hadPursuitRegistration) {
        m_log(
            "police-player native activities detached "
            "after AICopManager world-transition update");
    }
}

void PursuitComponent::ApplyPlayerBarrierFilter() {
    if (!m_config.m_bIgnoreTrackBarriers) {
        RestorePlayerBarrierFilter();
        return;
    }
    const auto race = GRaceStatusView::Get();
    if (!m_pursuitState.m_bBarrierFilterSupported ||
        !race.IsRaceTimerRunning() || !race.GetParameters()) {
        return;
    }
    m_barrierFilter.Apply(ISimableView(PlayerSimable()));
}

void PursuitComponent::RestorePlayerBarrierFilter() {
    m_barrierFilter.Restore(ISimableView(PlayerSimable()));
}

bool PursuitComponent::PolicePlayerMode(void** playerVehicleOut, void** playerSimableOut) {
    int gate = mode_gate::Ready;
    if (!m_config.m_bEnabled) gate = mode_gate::Disabled;
    if (!gate && !m_lifecycle.IsCoreReady()) gate = mode_gate::CoreUnavailable;

    void* playerSimable = gate ? nullptr : PlayerSimable();
    if (!gate && !playerSimable) gate = mode_gate::PlayerUnavailable;
    const ISimableView simable(playerSimable);
    const IVehicleView vehicle = simable.GetVehicle();
    void* playerVehicle = vehicle.GetNativeObject();
    if (!gate && !vehicle.IsValid()) gate = mode_gate::VehicleUnavailable;
    if (!gate && !vehicle.IsPoliceVehicle()) {
        gate = mode_gate::NotPoliceVehicle;
    }

    if (gate != m_pursuitState.m_nLastModeGate && m_config.m_bDebugLog) {
        switch (gate) {
            case mode_gate::Ready:
                m_log(
                    m_raceComponent.RaceIsActive()
                        ? "mode check: active COP player found in race"
                        : "mode check: active COP player found in FREEROAM");
                break;
            case mode_gate::Disabled: m_log("mode check: plugin disabled"); break;
            case mode_gate::CoreUnavailable: m_log("mode check: core police hooks unavailable"); break;
            case mode_gate::PlayerUnavailable: m_log("mode check: player simable unavailable"); break;
            case mode_gate::VehicleUnavailable: m_log("mode check: player IVehicle unavailable"); break;
            case mode_gate::NotPoliceVehicle: m_log("mode check: player vehicle name is not COP*"); break;
        }
        m_pursuitState.m_nLastModeGate = gate;
    }
    if (gate) return false;
    if (playerVehicleOut) *playerVehicleOut = playerVehicle;
    if (playerSimableOut) *playerSimableOut = playerSimable;
    return true;
}

SPolicePlayerFrameContext PursuitComponent::CapturePolicePlayerFrame() {
    SPolicePlayerFrameContext frame{};
    frame.m_bPoliceVehicle =
        PolicePlayerMode(
            &frame.m_pVehicle,
            &frame.m_pSimable);
    const GRaceStatusView raceStatus =
        GRaceStatusView::Get();
    frame.m_bLoading =
        raceStatus.IsLoading();
    frame.m_bFreeroam =
        raceStatus.IsFreeroam();
    frame.m_bRaceActive =
        raceStatus.IsRacing();
    bool raceGameplayReady = true;
    if (frame.m_bRaceActive) {
        void* const event =
            raceStatus.GetParameters();
        if (m_raceComponent.State().m_pRaceStartEvent != event) {
            m_raceComponent.State().m_pRaceStartEvent = event;
            m_raceComponent.State().m_bRaceGameplayReady = false;
            m_raceComponent.State().m_bRaceStartDeferredLogged = false;
        }
        if (!m_raceComponent.State().m_bRaceGameplayReady &&
            raceStatus.IsRaceTimerRunning()) {
            m_raceComponent.State().m_bRaceGameplayReady = true;
            static constexpr std::size_t kLineCapacity = 224;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "native race timer started; police runtime enabled after pre-race NIS: mode=%ld pursuitRaces=%ld require=%ld",
                raceStatus.GetRaceType(),
                m_config.m_bReworkPursuitRacesEnabled ? 1L : 0L,
                m_config.m_bRequirePursuitRaces ? 1L : 0L);
            m_log(line);
        }
        raceGameplayReady =
            m_raceComponent.State().m_bRaceGameplayReady;
        if (!raceGameplayReady &&
            !m_raceComponent.State().m_bRaceStartDeferredLogged) {
            m_log(
                "police runtime deferred until pre-race NIS and countdown complete");
            m_raceComponent.State().m_bRaceStartDeferredLogged = true;
        }
    } else {
        m_raceComponent.State().m_pRaceStartEvent = nullptr;
        m_raceComponent.State().m_bRaceGameplayReady = false;
        m_raceComponent.State().m_bRaceStartDeferredLogged = false;
    }
    frame.m_bDrivingSessionActive =
        frame.m_bPoliceVehicle &&
        raceStatus.IsDrivingSessionActive() &&
        raceGameplayReady;
    return frame;
}

void* PursuitComponent::CopManager() {
    return CAICopManager::Get().
        GetNativeObject();
}

bool PursuitComponent::ReadCopManagerPoliceRoster(
        void* manager, void*** data, int* capacity, int* count) {
    const auto roster =
        CAICopManager(manager).
            GetPoliceVehicleRoster();
    if (!roster.IsValid()) {
        return false;
    }
    if (data) *data = roster.GetData();
    if (capacity) *capacity = roster.GetCapacity();
    if (count) *count = roster.GetCount();
    return true;
}

bool PursuitComponent::IsVehicleInCopManagerPoliceRoster(
        void* manager, void* vehicle, int* rosterCount) {
    const auto roster =
        CAICopManager(manager).
            GetPoliceVehicleRoster();
    if (!cpa::GameMemory::IsReadable(vehicle) || !roster.IsValid()) {
        if (rosterCount) *rosterCount = -1;
        return false;
    }
    if (rosterCount) {
        *rosterCount = roster.GetCount();
    }
    return roster.Contains(vehicle);
}

bool PursuitComponent::PlayerPursuitPresentationActive() {
    if (!PoliceRuntimeHooksActive() ||
        !m_pursuit.GetSession().IsActive() ||
        !m_player.GetPursuitAI().inPursuit) {
        return false;
    }

    void* pursuit = m_pursuit.GetSession().activePursuit;
    if (!IPursuitView(pursuit).IsValid() ||
        IPursuitView(pursuit).IsPerpBusted()) {
        return false;
    }

    return !cpa::nfs::IsTerminalPursuitStatus(
        IPursuitView(pursuit).GetPursuitStatus());
}

void PursuitComponent::UpdateController() {
    const bool debugArrestKeyDown = (GetAsyncKeyState('Y') & cpa::platform::KeyDownMask) != 0;
    const bool debugArrestPressed = debugArrestKeyDown &&
        !m_pursuitState.m_bDebugArrestKeyWasDown && !m_audioComponent.IsGameAudioPaused();
    // Sample even outside gameplay, so holding Y through a transition does
    // not arrest the next target when the driving session resumes.
    m_pursuitState.m_bDebugArrestKeyWasDown = debugArrestKeyDown;
    m_targetingComponent.FreeroamRacers().Update(
        ISimableView(PlayerSimable()).GetVehicle(),
        m_config.m_bEnabled, m_audioComponent.IsGameAudioPaused(), GetTickCount());
    const SPolicePlayerFrameContext frame =
        CapturePolicePlayerFrame();
    void* playerVehicle = frame.m_pVehicle;
    void* playerSimable = frame.m_pSimable;
    const bool policeMode =
        frame.m_bPoliceVehicle;
    const bool drivingSessionActive =
        m_lifecycle.ShouldRun(frame);
    if (!drivingSessionActive) {
        if (frame.m_bLoading) {
            m_pursuit.ResetTargets();
            m_raceComponent.State().m_bPostRaceResultsPending = false;
            m_raceComponent.State().m_pCompletedPoliceRaceEvent = nullptr;
            m_raceComponent.State().m_pPendingVictoryPlayer = nullptr;
            m_raceComponent.State().m_pPendingVictoryEvent = nullptr;
            m_raceComponent.State().m_pVictoryPhotoEvent = nullptr;
            m_raceComponent.State().m_bVictoryPhotoSeen = false;
        } else {
            EnforceFreeRoamArrests(GetTickCount());
        }
        const bool heldPoliceRole =
            m_lifecycle.HoldsPoliceRole();
        if (m_lifecycle.WasRaceActive()) {
            if (!m_pursuitContinuation.IsPending() &&
                (m_pursuit.GetSession().IsActive() ||
                 m_pursuit.GetSession().IsJoining())) {
                m_targetingComponent.SuspendPoliceRacePursuit(
                    EPolicePursuitTransitionReason::
                        RaceExited,
                    GetTickCount());
            } else if (
                !m_pursuitContinuation.IsPending()) {
                m_pursuitContinuation.Reset();
            }
            m_lifecycle.SetRaceActive(false);
        }
        m_lifecycle.Suspend();
        // This flag is consumed by AICopManager and SoundAI hooks that can
        // run at other points in the same frame. Drop it before touching
        // native activity state so neither hook can resurrect the outgoing
        // PlayerCar or pursuit while GRaceStatus is changing worlds.
        InterlockedExchange(&m_pursuitState.m_bPoliceRuntimeActive, 0L);
        m_audioComponent.StopPolicePursuitMusic(
            frame.m_bLoading || frame.m_bDrivingSessionActive);
        m_pursuit.GetRadio().Clear();
        m_pursuit.GetBullhorn().Clear();
        m_raceComponent.Race().Reset();
        // Release only the current player's collision-mask lease.
        RestorePlayerBarrierFilter();
        m_targetingComponent.RacerHeat().Reset();
        m_pursuit.GetDiagnostics().m_pBullhornFailure = nullptr;
        m_pursuit.GetDiagnostics().m_pRadioPromotedPursuit = nullptr;
        m_pursuit.GetDiagnostics().m_pRadioPromotionFailure = nullptr;
        m_audioComponent.SynchronizePlayerSoundAiRegistration(
            nullptr, nullptr, false);
        if (heldPoliceRole) {
            m_audioComponent.UpdatePlayerPoliceLights(
                m_player.GetLights().m_pVehicle, false);
            m_hudComponent.SetPolicePlayerMinimapClassification(false);
            DetachPlayerFromPursuit();
            ReleasePolicePlayerRequestState();
            RestorePlayerBarrierFilter();
            m_pursuit.FocusTarget() = nullptr;
            m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
            m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
            m_pursuit.GetDetection().m_dwCandidateSince = 0;
            m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;
            m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
            m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
            m_pursuit.GetDetection().m_bPursuitKeyWasDown = false;
            m_pursuit.GetDetection().m_dwNextRequest = 0;
            m_hudComponent.Hud().GetState().m_szStatusText[0] = '\0';
            ResetBustedAiStopState();
            InterlockedExchangePointer(
                &m_pursuit.PendingVehicle(), nullptr);
            m_player.GetPursuitAI().StartPatrol();
            if (m_pursuit.PlayerTarget()) {
                Clear(m_pursuit.PlayerTarget());
            }
            m_player.GetPursuitAI().pursuitTarget =
                m_pursuit.PlayerTarget();
            m_player.SetAIObject(nullptr);
            m_player.GetAttachable().Reset();
            m_audioComponent.Siren().GetDiagnostics().m_bControllerDumped = false;
            m_log(
                policeMode
                    ? "police-player runtime detached for world transition"
                    : "police-player mode ended");
        }
        m_lifecycle.Detach();
        return;
    }
    if (m_player.IsBound() &&
        !m_player.IsBoundTo(
            playerSimable, playerVehicle)) {
        InterlockedExchange(&m_pursuitState.m_bPoliceRuntimeActive, 0L);
        m_audioComponent.StopPolicePursuitMusic(true);
        // Keep the old COM identity exposed until both native activities have
        // detached from the outgoing PlayerCar.
        m_audioComponent.SynchronizePlayerSoundAiRegistration(
            nullptr, nullptr, false);
        m_pursuit.GetRadio().Clear();
        m_pursuit.GetBullhorn().Clear();
        m_pursuit.GetDiagnostics().m_pBullhornFailure = nullptr;
        m_targetingComponent.RacerHeat().Reset();
        ReleasePolicePlayerRequestState();
        m_player.GetAttachable().Reset();
        m_player.SetAIObject(nullptr);
    }
    void* playerAiComObject =
        cpa::GameMemory::IsReadable(playerVehicle, game::layout::ComObjectSize)
            ? *reinterpret_cast<void**>(
                  static_cast<std::uint8_t*>(playerVehicle) +
                  sizeof(void*))
            : nullptr;
    m_player.SetAIObject(
        cpa::GameMemory::IsReadable(playerAiComObject)
            ? playerAiComObject
            : nullptr);
    if (!ValidatePolicePlayerOwnership(
            playerVehicle)) {
        InterlockedExchange(
            &m_pursuitState.m_bPoliceRuntimeActive,
            0L);
        m_lifecycle.Suspend();
        m_audioComponent.StopPolicePursuitMusic();
        m_audioComponent.SynchronizePlayerSoundAiRegistration(
            nullptr, nullptr, false);
        m_audioComponent.UpdatePlayerPoliceLights(
            m_player.GetLights().m_pVehicle,
            false);
        return;
    }
    const bool policeArrestRace =
        m_raceComponent.PoliceArrestRaceActive();
    const bool raceFeatures =
        m_raceComponent.PoliceRaceFeaturesEnabled() ||
        policeArrestRace;
    if (m_lifecycle.WasRaceActive() &&
        !policeArrestRace) {
        const bool suspended =
            m_targetingComponent.SuspendPoliceRacePursuit(
                EPolicePursuitTransitionReason::
                    RaceExited,
                GetTickCount());
        if (suspended) {
            m_audioComponent.StopPolicePursuitMusic(true);
            m_pursuit.GetRadio().Clear();
            m_pursuit.GetBullhorn().Clear();
            DetachPlayerFromPursuit();
            m_audioComponent.UpdatePlayerPoliceLights(
                m_player.GetLights().m_pVehicle,
                false);
        }
        m_lifecycle.Suspend();
    }
    const bool firstBinding =
        m_lifecycle.BeginBinding(
            playerSimable,
            playerVehicle);
    if (firstBinding) {
        m_targetingComponent.RacerHeat().Reset();
        // A results screen suspends the binding without replacing the world.
        // Carry only arrested, still-live vehicles into the new generation.
        // Loading clears the cache above, so recycled pointers cannot inherit
        // an arrest from the previous world.
        int retainedCount = 0;
        for (int index = 0; index < m_pursuit.TargetCount(); ++index) {
            auto target = m_pursuit.GetTargets()[index];
            if (target.arrestedInFreeRoam &&
                m_targetingComponent.IsTargetPresentInCurrentComponents(target)) {
                target.worldGeneration = m_lifecycle.GetWorldGeneration();
                m_pursuit.GetTargets()[retainedCount++] = target;
            }
        }
        for (int index = retainedCount; index < m_pursuit.TargetCount(); ++index)
            m_pursuit.GetTargets()[index] = {};
        m_pursuit.TargetCount() = retainedCount;
        m_pursuit.FocusTarget() = nullptr;
        m_pursuit.NextRetargetTime() = 0;
        m_hudComponent.Hud().GetState().m_szStatusText[0] = '\0';
        m_hudComponent.Hud().GetState().m_dwNextTelemetry = 0;
        m_hudComponent.Hud().GetState().m_pLastDebugTarget = nullptr;
        m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
        m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
        m_pursuit.GetDetection().m_dwCandidateSince = 0;
        m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;
        m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
        m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
        m_pursuit.GetDetection().m_bPursuitKeyWasDown = false;
        m_pursuit.GetDetection().m_dwNextRequest = 0;
        InterlockedExchangePointer(
            &m_pursuit.PendingVehicle(), nullptr);
        m_hudComponent.SetPolicePlayerMinimapClassification(true);
        if (GRaceStatusView::Get().IsFreeroam() &&
            m_pursuitContinuation.IsSuspended()) {
            m_pursuitContinuation.BeginResolve(
                m_lifecycle.GetWorldGeneration(),
                GetTickCount());
        }
        m_log("police-player mode active");
    }
    // Collision filtering is a police-player capability in every race.
    // Rework's pursuit-race switch controls race features, not barriers.
    if (m_raceComponent.RaceIsActive()) {
        ApplyPlayerBarrierFilter();
    } else {
        RestorePlayerBarrierFilter();
    }
    m_lifecycle.EnterPatrol();
    m_lifecycle.SetRaceActive(policeArrestRace);
    InterlockedExchange(
        &m_pursuitState.m_bTransitionCleanupComplete, 0L);
    InterlockedExchange(&m_pursuitState.m_bPoliceRuntimeActive, 1L);

    const DWORD now = GetTickCount();
    const bool playerPrepared =
        PreparePolicePlayerRequest(
            playerVehicle, playerSimable);
    m_audioComponent.SynchronizePlayerSoundAiRegistration(
        playerVehicle, playerSimable,
        playerPrepared);
    SynchronizePolicePlayerPursuit(
        playerVehicle, now);
    const bool refreshDue =
        static_cast<LONG>(
            m_pursuit.NextRetargetTime() - now) <= 0;
    if (refreshDue) {
        m_pursuit.NextRetargetTime() =
            now + m_config.m_dwRetargetInterval;
        if (raceFeatures) {
            m_targetingComponent.RefreshPursuitTargets(
                playerVehicle, playerSimable);
        } else {
            m_targetingComponent.RefreshFreeRoamTargets(
                playerVehicle, playerSimable);
        }
        m_targetingComponent.SynchronizeRacerHeat();
    }

    const bool continuingPursuit =
        !policeArrestRace &&
        m_targetingComponent.UpdateContinuedPursuit(
            playerVehicle,
            playerSimable,
            now);
    m_targetingComponent.UpdatePursuitTargetSelection(
        playerVehicle,
        playerSimable,
        policeArrestRace,
        now);
    UpdateBustedAiRacerControl(now, debugArrestPressed);
    if (policeArrestRace) {
        m_targetingComponent.ObservePoliceRacePursuitContinuation();
        const bool raceFinalized =
            m_raceComponent.UpdatePoliceRaceObjective(
                playerVehicle, playerSimable, now);
        m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
        m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
        m_pursuit.GetDetection().m_dwCandidateSince = 0;
        m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;
        m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
        m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
        if (raceFinalized) {
            InterlockedExchange(
                &m_pursuitState.m_bPoliceRuntimeActive, 0L);
            return;
        }
    } else {
        if (m_raceComponent.Race().GetRules().IsActive()) {
            m_raceComponent.Race().Reset();
        }
        if (!continuingPursuit) {
            m_targetingComponent.UpdateSpeedingRacerDetection(
                playerVehicle, playerSimable, now);
        }
    }
    m_audioComponent.UpdatePlayerPoliceLights(
        playerVehicle,
        m_audioComponent.PolicePlayerEmergencyEquipmentActive());
    if (refreshDue) {
        void* racer = raceFeatures
            ? m_targetingComponent.SelectStableRacer(playerVehicle)
            : m_pursuit.FocusTarget();
        m_targetingComponent.RetargetAllCops(playerVehicle, playerSimable, racer);
        SynchronizePolicePlayerPursuit(
            playerVehicle, now);
        // AddVehicle changes the target's native contingent immediately.
        m_targetingComponent.RefreshNativePursuitState();
    }
    m_targetingComponent.UpdatePlayerPursuitObservation(
        playerVehicle, now);
    if (refreshDue) {
        LogPlayerPursuitTelemetry(now);
    }
    m_audioComponent.SynchronizePoliceRadioContext();
    m_audioComponent.SynchronizePolicePursuitMusic(
        playerVehicle,
        policeArrestRace);
    m_audioComponent.SynchronizePoliceBullhorn(
        playerVehicle, now);
    m_audioComponent.SynchronizeSuspectObservations(now);
    if (m_pursuit.GetSession().IsActive() ||
        m_pursuit.GetSession().IsJoining() ||
        m_pursuitContinuation.IsJoinPending()) {
        m_lifecycle.EnterPursuit();
    } else {
        m_lifecycle.EnterPatrol();
    }
}

void PursuitComponent::ClearLegacyPersonalTarget(void* copGoalThis) {
    if (!copGoalThis) return;
    auto* vehiclePart =
        static_cast<std::uint8_t*>(copGoalThis) -
        game::layout::AiCopPursuitInterfaceDelta;
    using Fn = void*(CPA_THISCALL*)(void*);
    const auto getTarget =
        cpa::GameMemory::VirtualFunction<Fn>(vehiclePart, game::slot::LegacyGetTarget);
    Clear(getTarget ? getTarget(vehiclePart) : nullptr);
}

void PursuitComponent::OnSetCopGoal(
        void* self, void* requestedTarget, void* requestedSimable) {
    void* playerVehicle = nullptr;
    void* playerSimable = nullptr;
    if (!PolicePlayerMode(&playerVehicle, &playerSimable)) {
        m_hooks.m_pSetCopGoal(self, requestedTarget, requestedSimable);
        return;
    }
    void* candidate = requestedSimable;
    if (!candidate) candidate = nfs::AITargetView(requestedTarget).GetSimable();
    if (candidate != playerSimable) {
        m_hooks.m_pSetCopGoal(self, requestedTarget, requestedSimable);
        return;
    }
    if (m_pursuit.TargetCount() == 0) {
        m_targetingComponent.RefreshPursuitTargets(playerVehicle, playerSimable);
    }
    auto* ai = static_cast<std::uint8_t*>(self) -
        game::layout::AiCopPursuitInterfaceDelta;
    auto* replacement =
        IVehicleAIView(ai).IsPoliceUnit()
            ? m_targetingComponent.SelectBalancedTarget(IVehicleAIView(ai).GetVehicle().GetNativeObject())
            : m_targetingComponent.FindPursuitTarget(m_targetingComponent.SelectStableRacer(playerVehicle));
    if (replacement) {
        ++replacement->assignedCops;
        m_hooks.m_pSetCopGoal(
            self, nullptr, replacement->simable);
    } else {
        ClearLegacyPersonalTarget(self);
    }
}

void PursuitComponent::OnScriptSpawnCop(
        void* requestedElement, const char* vehicleName,
        bool inPursuit, bool roadBlock) {
    void* playerVehicle = nullptr;
    void* playerSimable = nullptr;
    if (PolicePlayerMode(&playerVehicle, &playerSimable) &&
        requestedElement == playerSimable) {
        void* racer = m_targetingComponent.SelectStableRacer(playerVehicle);
        if (racer) requestedElement = racer;
    }
    m_hooks.m_pScriptSpawnCop(
        requestedElement, vehicleName, inPursuit, roadBlock);
    if (roadBlock &&
        m_pursuit.GetSession().IsActive() &&
        requestedElement ==
            m_pursuit.GetSession().activeTarget &&
        IPursuitView(m_pursuit.GetSession().activePursuit).IsValid()) {
        m_pursuit.GetRadio().QueueRoadblockReport(
            m_pursuit.GetSession().activePursuit,
            GetTickCount());
        m_log(
            "roadblock spawned; native RoadblockFlow report queued");
    }
}

}  // namespace cpa::runtime
