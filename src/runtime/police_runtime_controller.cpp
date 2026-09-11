#include "runtime/police_runtime.hpp"
#include "core/numeric_constants.hpp"

#include <cstddef>
#include "core/platform_constants.hpp"
#include "core/logger.hpp"
#include "core/code_patch.hpp"
#include "runtime/runtime_constants.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace cpa::runtime {

using namespace cpa::hooks;

void PoliceRuntime::DebugWrite(const char* message) {
    cpa::Logger::Write(message, m_config.m_bDebugLog);
}

std::uintptr_t PoliceRuntime::Rebase(std::uintptr_t preferredAddress) {
    return cpa::GameMemory::Rebase(preferredAddress);
}

bool PoliceRuntime::IsReadable(const void* ptr, std::size_t size) {
    return cpa::GameMemory::IsReadable(ptr, size);
}

void PoliceRuntime::SynchronizePlayerPursuitSight() {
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
        DebugWrite(
            "police-player target visibility synchronized with AIPursuit");
        m_player.GetDiagnostics().m_bPursuitSightSynchronized = true;
    }
    if (restoredActiveChase) {
        DebugWrite(
            "police-player sight restored native pursuit from cooldown to active chase");
    }
}

void PoliceRuntime::LogPlayerPursuitTelemetry(DWORD now) {
    if (static_cast<LONG>(
            m_hud.GetState().m_dwNextTelemetry - now) > 0) {
        return;
    }
    m_hud.GetState().m_dwNextTelemetry =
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
        IsReadable(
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
        if (IsReadable(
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
        if (IsReadable(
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
            BackupCountdownSeconds(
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
        m_world.m_bInsideMinimapTick ? 1 : 0);
    DebugWrite(line);
}

void PoliceRuntime::DetachPlayerFromPursuit(
        bool preserveTargetSwitch) {
    m_player.GetPursuitAI().SetNativePursuitRetention(false);
    if (!preserveTargetSwitch) {
        m_pursuit.GetTargetSelector().CancelSwitch();
    }
    void* pursuit = m_pursuit.NativePursuit();
    void* playerVehicle =
        IsReadable(m_pursuit.RegisteredVehicle())
            ? m_pursuit.RegisteredVehicle()
            : m_player.GetVehicle();
    void* playerAi =
        IsReadable(playerVehicle)
            ? IVehicleView(playerVehicle).GetAIVehiclePtr().GetNativeObject()
            : nullptr;
    if (IPursuitView(pursuit).IsValid()) {
        if (CAICopManager::Get().ClearSupportRequestIf(
                pursuit)) {
            DebugWrite(
                "cancelled native reinforcement request "
                "before police-player pursuit detach");
        }
    }
    if (IPursuitView(pursuit).IsValid() &&
        IsReadable(playerVehicle)) {
        IPursuitView(pursuit).RemoveVehicle(playerVehicle);
    }
    if (IsReadable(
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
        DebugWrite("police player detached from AI racer pursuit");
    }
}

void PoliceRuntime::Acquire(void* target, void* simable) {
    nfs::AITargetView(target).Acquire(simable);
}

void PoliceRuntime::Clear(void* target) {
    nfs::AITargetView(target).Clear();
}

void* PoliceRuntime::PlayerSimable() {
    const auto getPlayer = reinterpret_cast<GetGameElementFn>(
        Rebase(game::address::function::GetPlayerGameElement));
    return getPlayer ? getPlayer(0) : nullptr;
}

bool PoliceRuntime::RaceIsActive() {
    return GRaceStatusView::Get().IsRacing();
}

void* PoliceRuntime::RaceParameters() {
    return GRaceStatusView::Get().GetParameters();
}

int PoliceRuntime::CurrentRaceType() {
    return GRaceStatusView::Get().GetRaceType();
}

bool PoliceRuntime::PoliceArrestRaceActive() {
    // Callers establish police-player mode separately. Its race outcome
    // must not depend on Rework's pursuit-race switch: otherwise the
    // installed knockout/finish guards pass PlayerCar to the stock script
    // and the arrest objective never runs (pursuitRaces=0, require=1).
    // Keep protection and objective completion behind the same boundary.
    return RaceIsActive();
}

bool PoliceRuntime::PolicePlayerDrivingSessionActive() {
    return GRaceStatusView::Get().
        IsDrivingSessionActive();
}

bool PoliceRuntime::PoliceRuntimeHooksActive() {
    return InterlockedCompareExchange(
               &m_world.m_bPoliceRuntimeActive, 0L, 0L) != 0 &&
        m_lifecycle.IsRuntimeActive() &&
        PolicePlayerDrivingSessionActive();
}

void PoliceRuntime::CancelOutgoingPolicePlayerPursuitRequest(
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
        DebugWrite(
            "cancelled outgoing PlayerCar pursuit request "
            "before world transition");
    }
}

void PoliceRuntime::CompletePoliceWorldTransitionCleanup() {
    if (InterlockedCompareExchange(
            &m_world.m_bTransitionCleanupComplete,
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
    SynchronizePlayerSoundAiRegistration(
        nullptr, nullptr, false);
    if (hadPursuitRegistration) {
        DetachPlayerFromPursuit();
    }

    m_pursuit.GetRadio().Clear();
    m_pursuit.GetBullhorn().Clear();
    if (hadSoundRegistration ||
        hadPursuitRegistration) {
        DebugWrite(
            "police-player native activities detached "
            "after AICopManager world-transition update");
    }
}

void PoliceRuntime::ApplyPlayerBarrierFilter() {
    if (!m_config.m_bIgnoreTrackBarriers) {
        RestorePlayerBarrierFilter();
        return;
    }
    const auto race = GRaceStatusView::Get();
    if (!m_world.m_bBarrierFilterSupported ||
        !race.IsRaceTimerRunning() || !race.GetParameters()) {
        return;
    }
    m_barrierFilter.Apply(ISimableView(PlayerSimable()));
}

void PoliceRuntime::RestorePlayerBarrierFilter() {
    m_barrierFilter.Restore(ISimableView(PlayerSimable()));
}

bool PoliceRuntime::PolicePlayerMode(void** playerVehicleOut, void** playerSimableOut) {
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

    if (gate != m_world.m_nLastModeGate && m_config.m_bDebugLog) {
        switch (gate) {
            case mode_gate::Ready:
                DebugWrite(
                    RaceIsActive()
                        ? "mode check: active COP player found in race"
                        : "mode check: active COP player found in FREEROAM");
                break;
            case mode_gate::Disabled: DebugWrite("mode check: plugin disabled"); break;
            case mode_gate::CoreUnavailable: DebugWrite("mode check: core police hooks unavailable"); break;
            case mode_gate::PlayerUnavailable: DebugWrite("mode check: player simable unavailable"); break;
            case mode_gate::VehicleUnavailable: DebugWrite("mode check: player IVehicle unavailable"); break;
            case mode_gate::NotPoliceVehicle: DebugWrite("mode check: player vehicle name is not COP*"); break;
        }
        m_world.m_nLastModeGate = gate;
    }
    if (gate) return false;
    if (playerVehicleOut) *playerVehicleOut = playerVehicle;
    if (playerSimableOut) *playerSimableOut = playerSimable;
    return true;
}

SPolicePlayerFrameContext PoliceRuntime::CapturePolicePlayerFrame() {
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
        if (m_world.m_pRaceStartEvent != event) {
            m_world.m_pRaceStartEvent = event;
            m_world.m_bRaceGameplayReady = false;
            m_world.m_bRaceStartDeferredLogged = false;
        }
        if (!m_world.m_bRaceGameplayReady &&
            raceStatus.IsRaceTimerRunning()) {
            m_world.m_bRaceGameplayReady = true;
            static constexpr std::size_t kLineCapacity = 224;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "native race timer started; police runtime enabled after pre-race NIS: mode=%ld pursuitRaces=%ld require=%ld",
                raceStatus.GetRaceType(),
                m_config.m_bReworkPursuitRacesEnabled ? 1L : 0L,
                m_config.m_bRequirePursuitRaces ? 1L : 0L);
            DebugWrite(line);
        }
        raceGameplayReady =
            m_world.m_bRaceGameplayReady;
        if (!raceGameplayReady &&
            !m_world.m_bRaceStartDeferredLogged) {
            DebugWrite(
                "police runtime deferred until pre-race NIS and countdown complete");
            m_world.m_bRaceStartDeferredLogged = true;
        }
    } else {
        m_world.m_pRaceStartEvent = nullptr;
        m_world.m_bRaceGameplayReady = false;
        m_world.m_bRaceStartDeferredLogged = false;
    }
    frame.m_bDrivingSessionActive =
        frame.m_bPoliceVehicle &&
        raceStatus.IsDrivingSessionActive() &&
        raceGameplayReady;
    return frame;
}

bool PoliceRuntime::PoliceRaceFeaturesEnabled() {
    return RaceIsActive() &&
        (!m_config.m_bRequirePursuitRaces || m_config.m_bReworkPursuitRacesEnabled);
}

bool PoliceRuntime::IsRaceOpponent(
        void* racerSimable, void* playerSimable) {
    if (!racerSimable ||
        racerSimable == playerSimable) {
        return false;
    }
    return GRaceStatusView::Get().
        ContainsRacer(racerSimable);
}

bool PoliceRuntime::IsResolvedRaceOpponent(void* racerSimable) {
    void* const event = RaceParameters();
    return m_race.IsArrestedOpponent(
               event, racerSimable) ||
        m_race.IsFinishedOpponent(
               event, racerSimable);
}

PoliceRaceRoster PoliceRuntime::ReadPoliceRaceRoster(
        void* playerSimable) {
    PoliceRaceRoster roster{};
    const GRaceStatusView race =
        GRaceStatusView::Get();
    for (int index = 0;
         index < race.GetRacerCount();
         ++index) {
        const auto info = race.GetRacer(index);
        void* simable = info.GetSimable();
        if (!simable || simable == playerSimable) {
            continue;
        }
        ++roster.opponents;
        if (m_race.IsFinishedOpponent(race.GetParameters(), simable)) {
            ++roster.escaped;
            continue;
        }
        if (info.IsBusted() ||
            m_race.IsArrestedOpponent(
                race.GetParameters(), simable)) {
            ++roster.arrested;
            continue;
        }
        if (info.IsFinished()) {
            ++roster.escaped;
        } else if (info.IsDisabled() || info.DidNotFinish()) {
            ++roster.disabledWithoutArrest;
        }
    }
    // Native teardown may remove the Simable from the live game-element
    // table before the final HUD tick. Event records remain authoritative.
    for (int i = 0; i < m_race.GetArrestedOpponentCount(); ++i) {
        void* racer = m_race.GetArrestedOpponent(i);
        if (m_race.IsArrestedOpponent(race.GetParameters(), racer) &&
            !race.ContainsRacer(racer)) {
            ++roster.opponents;
            ++roster.arrested;
        }
    }
    for (int i = 0; i < m_race.GetFinishedOpponentCount(); ++i) {
        void* racer = m_race.GetFinishedOpponent(i);
        if (m_race.IsFinishedOpponent(race.GetParameters(), racer) &&
            !race.ContainsRacer(racer)) {
            ++roster.opponents;
            ++roster.escaped;
        }
    }
    return roster;
}

bool PoliceRuntime::RacerInfoAllowsTarget(void* simable) {
    const GRaceStatusView race =
        GRaceStatusView::Get();
    if (m_race.IsArrestedOpponent(
            race.GetParameters(), simable) ||
        m_race.IsFinishedOpponent(
            race.GetParameters(), simable)) {
        return false;
    }
    const auto racer = race.FindRacer(simable);
    return racer.IsAvailablePursuitTarget();
}

bool PoliceRuntime::IsUsableRacer(void* wantedSimable) {
    if (!wantedSimable || !RacerInfoAllowsTarget(wantedSimable)) return false;
    const IVehicleView vehicle =
        ISimableView(wantedSimable).GetVehicle();
    return vehicle.IsValid() &&
        vehicle.IsActive() &&
        !vehicle.IsDestroyed();
}

float PoliceRuntime::DistanceSquared(const Vector3& a, const Vector3& b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    const float dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}

bool PoliceRuntime::IsRacerDetected(
        void* playerVehicle, const PursuitTargetContext& target) {
    const IVehicleView player(playerVehicle);
    const IVehicleView racer(target.vehicle);
    const Vector3* playerPosition = player.GetPosition();
    const Vector3* targetPosition = racer.GetPosition();
    if (!playerPosition || !targetPosition) {
        return false;
    }

    // Target contexts are refreshed on the retarget interval, but pursuit
    // perception is sampled every frame.  Never reject a newly selected
    // visible target using the previous refresh's cached distance.
    const float distanceSquared =
        DistanceSquared(*playerPosition, *targetPosition);
    const float maximumDistanceSquared =
        m_config.m_fDetectionRange * m_config.m_fDetectionRange;
    if (distanceSquared > maximumDistanceSquared) {
        return false;
    }
    if (distanceSquared <=
        kCloseRangeDetectionMeters * kCloseRangeDetectionMeters) {
        return true;
    }

    Vector3 heading{};
    if (!player.ComputeHeading(heading)) {
        return false;
    }
    const float dx = targetPosition->x - playerPosition->x;
    const float dz = targetPosition->z - playerPosition->z;
    const float horizontalDistanceSquared = dx * dx + dz * dz;
    if (horizontalDistanceSquared < cpa::numeric::MinimumHeadingLengthSquared) return true;
    const float inverseDistance =
        1.0f / std::sqrt(horizontalDistanceSquared);
    const float directionDot =
        heading.x * dx * inverseDistance +
        heading.z * dz * inverseDistance;
    return directionDot >= m_config.m_fDetectionFOVCosine;
}

void PoliceRuntime::UpdatePlayerPursuitObservation(
        void* playerVehicle, DWORD now) {
    auto& pursuitAi = m_player.GetPursuitAI();
    void* observedTarget =
        m_pursuit.GetSession().IsActive()
            ? m_pursuit.GetSession().activeTarget
            : m_pursuit.FocusTarget();
    auto* target = FindPursuitTarget(observedTarget);
    PursuitTargetContext directTarget{};
    if (!target && observedTarget) {
        directTarget.simable = observedTarget;
        directTarget.vehicle =
            ISimableView(observedTarget).
                GetVehicle().GetNativeObject();
        target = directTarget.vehicle
            ? &directTarget
            : nullptr;
    }
    pursuitAi.canSeeTarget =
        pursuitAi.inPursuit &&
        target &&
        IsRacerDetected(playerVehicle, *target);
    if (pursuitAi.canSeeTarget) {
        pursuitAi.targetSeenAt = now;
    }
    SynchronizePlayerPursuitSight();
}

void* PoliceRuntime::CopManager() {
    return CAICopManager::Get().
        GetNativeObject();
}

bool PoliceRuntime::ReadCopManagerPoliceRoster(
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

bool PoliceRuntime::IsVehicleInCopManagerPoliceRoster(
        void* manager, void* vehicle, int* rosterCount) {
    const auto roster =
        CAICopManager(manager).
            GetPoliceVehicleRoster();
    if (!IsReadable(vehicle) || !roster.IsValid()) {
        if (rosterCount) *rosterCount = -1;
        return false;
    }
    if (rosterCount) {
        *rosterCount = roster.GetCount();
    }
    return roster.Contains(vehicle);
}

void PoliceRuntime::SetPolicePlayerMinimapClassification(bool enabled) {
    if (!m_hud.SetPoliceMinimapEnabled(enabled)) return;
    DebugWrite(
        enabled
            ? "local player minimap marker styled as police"
            : "normal player minimap marker restored");
}

void PoliceRuntime::ApplyPolicePlayerMinimapStyle(
        CHudMinimap& minimap) {
    const bool styledMarker =
        m_hud.ApplyPoliceMinimapStyle(
            minimap,
            PolicePlayerEmergencyEquipmentActive());
    if (styledMarker &&
        !m_hud.GetState().m_bMinimapStyleLogged) {
        DebugWrite(
            "dedicated local-player minimap marker recolored as police");
        m_hud.GetState().m_bMinimapStyleLogged = true;
    }
}

void PoliceRuntime::UpdatePlayerPoliceLights(
        void* playerVehicle, bool active) {
    if (m_player.GetLights().m_pVehicle != playerVehicle) {
        if (IsReadable(m_player.GetLights().m_pVehicle)) {
            IVehicleView(
                m_player.GetLights().m_pVehicle).
                SetPoliceLights(false);
        }
        m_player.GetLights().m_pVehicle =
            IsReadable(playerVehicle) ? playerVehicle : nullptr;
        m_player.GetLights().m_nActiveChannels = 0u;
    }
    const std::uint32_t desiredChannels = active
        ? game::vehicle_light::PoliceAll
        : 0u;
    if (!m_player.GetLights().m_pVehicle ||
        m_player.GetLights().m_nActiveChannels == desiredChannels) {
        return;
    }
    auto vehicle = IVehicleView(m_player.GetLights().m_pVehicle);
    const std::uint32_t disabledChannels =
        m_player.GetLights().m_nActiveChannels & ~desiredChannels;
    const std::uint32_t enabledChannels =
        desiredChannels & ~m_player.GetLights().m_nActiveChannels;
    bool updated = true;
    if (disabledChannels != 0u) {
        updated = vehicle.SetPoliceLightChannels(
            disabledChannels, false) && updated;
    }
    if (enabledChannels != 0u) {
        updated = vehicle.SetPoliceLightChannels(
            enabledChannels, true) && updated;
    }
    if (!updated) return;
    m_player.GetLights().m_nActiveChannels = desiredChannels;
    DebugWrite(
        active
            ? "native PlayerCar police-light channels enabled"
            : "native PlayerCar police-light channels disabled");
}

bool PoliceRuntime::PlayerPursuitPresentationActive() {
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

bool PoliceRuntime::PolicePlayerEmergencyEquipmentActive() {
    return PlayerPursuitPresentationActive() ||
        m_pursuitContinuation.IsJoinPending() ||
        (m_pursuit.GetTargetSelector().
             IsInProgress() &&
         m_pursuit.GetSession().IsJoining());
}

void PoliceRuntime::UpdateController() {
    const bool debugArrestKeyDown = (GetAsyncKeyState('Y') & cpa::platform::KeyDownMask) != 0;
    const bool debugArrestPressed = debugArrestKeyDown &&
        !m_world.m_bDebugArrestKeyWasDown && !IsGameAudioPaused();
    // Sample even outside gameplay, so holding Y through a transition does
    // not arrest the next target when the driving session resumes.
    m_world.m_bDebugArrestKeyWasDown = debugArrestKeyDown;
    m_freeroamRacers.Update(
        ISimableView(PlayerSimable()).GetVehicle(),
        m_config.m_bEnabled, IsGameAudioPaused(), GetTickCount());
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
            m_world.m_bPostRaceResultsPending = false;
            m_world.m_pCompletedPoliceRaceEvent = nullptr;
            m_world.m_pPendingVictoryPlayer = nullptr;
            m_world.m_pPendingVictoryEvent = nullptr;
            m_world.m_pVictoryPhotoEvent = nullptr;
            m_world.m_bVictoryPhotoSeen = false;
        } else {
            EnforceFreeRoamArrests(GetTickCount());
        }
        const bool heldPoliceRole =
            m_lifecycle.HoldsPoliceRole();
        if (m_lifecycle.WasRaceActive()) {
            if (!m_pursuitContinuation.IsPending() &&
                (m_pursuit.GetSession().IsActive() ||
                 m_pursuit.GetSession().IsJoining())) {
                SuspendPoliceRacePursuit(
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
        InterlockedExchange(&m_world.m_bPoliceRuntimeActive, 0L);
        StopPolicePursuitMusic(
            frame.m_bLoading || frame.m_bDrivingSessionActive);
        m_pursuit.GetRadio().Clear();
        m_pursuit.GetBullhorn().Clear();
        m_race.Reset();
        // Release only the current player's collision-mask lease.
        RestorePlayerBarrierFilter();
        m_racerHeat.Reset();
        m_pursuit.GetDiagnostics().m_pBullhornFailure = nullptr;
        m_pursuit.GetDiagnostics().m_pRadioPromotedPursuit = nullptr;
        m_pursuit.GetDiagnostics().m_pRadioPromotionFailure = nullptr;
        SynchronizePlayerSoundAiRegistration(
            nullptr, nullptr, false);
        if (heldPoliceRole) {
            UpdatePlayerPoliceLights(
                m_player.GetLights().m_pVehicle, false);
            SetPolicePlayerMinimapClassification(false);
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
            m_hud.GetState().m_szStatusText[0] = '\0';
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
            m_siren.GetDiagnostics().m_bControllerDumped = false;
            DebugWrite(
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
        InterlockedExchange(&m_world.m_bPoliceRuntimeActive, 0L);
        StopPolicePursuitMusic(true);
        // Keep the old COM identity exposed until both native activities have
        // detached from the outgoing PlayerCar.
        SynchronizePlayerSoundAiRegistration(
            nullptr, nullptr, false);
        m_pursuit.GetRadio().Clear();
        m_pursuit.GetBullhorn().Clear();
        m_pursuit.GetDiagnostics().m_pBullhornFailure = nullptr;
        m_racerHeat.Reset();
        ReleasePolicePlayerRequestState();
        m_player.GetAttachable().Reset();
        m_player.SetAIObject(nullptr);
    }
    void* playerAiComObject =
        IsReadable(playerVehicle, game::layout::ComObjectSize)
            ? *reinterpret_cast<void**>(
                  static_cast<std::uint8_t*>(playerVehicle) +
                  sizeof(void*))
            : nullptr;
    m_player.SetAIObject(
        IsReadable(playerAiComObject)
            ? playerAiComObject
            : nullptr);
    if (!ValidatePolicePlayerOwnership(
            playerVehicle)) {
        InterlockedExchange(
            &m_world.m_bPoliceRuntimeActive,
            0L);
        m_lifecycle.Suspend();
        StopPolicePursuitMusic();
        SynchronizePlayerSoundAiRegistration(
            nullptr, nullptr, false);
        UpdatePlayerPoliceLights(
            m_player.GetLights().m_pVehicle,
            false);
        return;
    }
    const bool policeArrestRace =
        PoliceArrestRaceActive();
    const bool raceFeatures =
        PoliceRaceFeaturesEnabled() ||
        policeArrestRace;
    if (m_lifecycle.WasRaceActive() &&
        !policeArrestRace) {
        const bool suspended =
            SuspendPoliceRacePursuit(
                EPolicePursuitTransitionReason::
                    RaceExited,
                GetTickCount());
        if (suspended) {
            StopPolicePursuitMusic(true);
            m_pursuit.GetRadio().Clear();
            m_pursuit.GetBullhorn().Clear();
            DetachPlayerFromPursuit();
            UpdatePlayerPoliceLights(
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
        m_racerHeat.Reset();
        // A results screen suspends the binding without replacing the world.
        // Carry only arrested, still-live vehicles into the new generation.
        // Loading clears the cache above, so recycled pointers cannot inherit
        // an arrest from the previous world.
        int retainedCount = 0;
        for (int index = 0; index < m_pursuit.TargetCount(); ++index) {
            auto target = m_pursuit.GetTargets()[index];
            if (target.arrestedInFreeRoam &&
                IsTargetPresentInCurrentComponents(target)) {
                target.worldGeneration = m_lifecycle.GetWorldGeneration();
                m_pursuit.GetTargets()[retainedCount++] = target;
            }
        }
        for (int index = retainedCount; index < m_pursuit.TargetCount(); ++index)
            m_pursuit.GetTargets()[index] = {};
        m_pursuit.TargetCount() = retainedCount;
        m_pursuit.FocusTarget() = nullptr;
        m_pursuit.NextRetargetTime() = 0;
        m_hud.GetState().m_szStatusText[0] = '\0';
        m_hud.GetState().m_dwNextTelemetry = 0;
        m_hud.GetState().m_pLastDebugTarget = nullptr;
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
        SetPolicePlayerMinimapClassification(true);
        if (GRaceStatusView::Get().IsFreeroam() &&
            m_pursuitContinuation.IsSuspended()) {
            m_pursuitContinuation.BeginResolve(
                m_lifecycle.GetWorldGeneration(),
                GetTickCount());
        }
        DebugWrite("police-player mode active");
    }
    // Collision filtering is a police-player capability in every race.
    // Rework's pursuit-race switch controls race features, not barriers.
    if (RaceIsActive()) {
        ApplyPlayerBarrierFilter();
    } else {
        RestorePlayerBarrierFilter();
    }
    m_lifecycle.EnterPatrol();
    m_lifecycle.SetRaceActive(policeArrestRace);
    InterlockedExchange(
        &m_world.m_bTransitionCleanupComplete, 0L);
    InterlockedExchange(&m_world.m_bPoliceRuntimeActive, 1L);

    const DWORD now = GetTickCount();
    const bool playerPrepared =
        PreparePolicePlayerRequest(
            playerVehicle, playerSimable);
    SynchronizePlayerSoundAiRegistration(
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
            RefreshPursuitTargets(
                playerVehicle, playerSimable);
        } else {
            RefreshFreeRoamTargets(
                playerVehicle, playerSimable);
        }
        SynchronizeRacerHeat();
    }

    const bool continuingPursuit =
        !policeArrestRace &&
        UpdateContinuedPursuit(
            playerVehicle,
            playerSimable,
            now);
    UpdatePursuitTargetSelection(
        playerVehicle,
        playerSimable,
        policeArrestRace,
        now);
    UpdateBustedAiRacerControl(now, debugArrestPressed);
    if (policeArrestRace) {
        ObservePoliceRacePursuitContinuation();
        const bool raceFinalized =
            UpdatePoliceRaceObjective(
                playerVehicle, playerSimable, now);
        m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
        m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
        m_pursuit.GetDetection().m_dwCandidateSince = 0;
        m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;
        m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
        m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
        if (raceFinalized) {
            InterlockedExchange(
                &m_world.m_bPoliceRuntimeActive, 0L);
            return;
        }
    } else {
        if (m_race.GetRules().IsActive()) {
            m_race.Reset();
        }
        if (!continuingPursuit) {
            UpdateSpeedingRacerDetection(
                playerVehicle, playerSimable, now);
        }
    }
    UpdatePlayerPoliceLights(
        playerVehicle,
        PolicePlayerEmergencyEquipmentActive());
    if (refreshDue) {
        void* racer = raceFeatures
            ? SelectStableRacer(playerVehicle)
            : m_pursuit.FocusTarget();
        RetargetAllCops(playerVehicle, playerSimable, racer);
        SynchronizePolicePlayerPursuit(
            playerVehicle, now);
        // AddVehicle changes the target's native contingent immediately.
        RefreshNativePursuitState();
    }
    UpdatePlayerPursuitObservation(
        playerVehicle, now);
    if (refreshDue) {
        LogPlayerPursuitTelemetry(now);
    }
    SynchronizePoliceRadioContext();
    SynchronizePolicePursuitMusic(
        playerVehicle,
        policeArrestRace);
    SynchronizePoliceBullhorn(
        playerVehicle, now);
    SynchronizeSuspectObservations(now);
    if (m_pursuit.GetSession().IsActive() ||
        m_pursuit.GetSession().IsJoining() ||
        m_pursuitContinuation.IsJoinPending()) {
        m_lifecycle.EnterPursuit();
    } else {
        m_lifecycle.EnterPatrol();
    }
}

void PoliceRuntime::ClearLegacyPersonalTarget(void* copGoalThis) {
    if (!copGoalThis) return;
    auto* vehiclePart =
        static_cast<std::uint8_t*>(copGoalThis) -
        game::layout::AiCopPursuitInterfaceDelta;
    using Fn = void*(CPA_THISCALL*)(void*);
    const auto getTarget =
        VirtualFunction<Fn>(vehiclePart, game::slot::LegacyGetTarget);
    Clear(getTarget ? getTarget(vehiclePart) : nullptr);
}

void PoliceRuntime::OnSetCopGoal(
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
        RefreshPursuitTargets(playerVehicle, playerSimable);
    }
    auto* ai = static_cast<std::uint8_t*>(self) -
        game::layout::AiCopPursuitInterfaceDelta;
    auto* replacement =
        IVehicleAIView(ai).IsPoliceUnit()
            ? SelectBalancedTarget(IVehicleAIView(ai).GetVehicle().GetNativeObject())
            : FindPursuitTarget(SelectStableRacer(playerVehicle));
    if (replacement) {
        ++replacement->assignedCops;
        m_hooks.m_pSetCopGoal(
            self, nullptr, replacement->simable);
    } else {
        ClearLegacyPersonalTarget(self);
    }
}

void PoliceRuntime::OnScriptSpawnCop(
        void* requestedElement, const char* vehicleName,
        bool inPursuit, bool roadBlock) {
    void* playerVehicle = nullptr;
    void* playerSimable = nullptr;
    if (PolicePlayerMode(&playerVehicle, &playerSimable) &&
        requestedElement == playerSimable) {
        void* racer = SelectStableRacer(playerVehicle);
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
        DebugWrite(
            "roadblock spawned; native RoadblockFlow report queued");
    }
}

void PoliceRuntime::WriteRelativeJump(
        std::uint8_t* instruction, const void* destination) {
    cpa::CodePatcher::WriteRelativeJump(instruction, destination);
}

}  // namespace cpa::runtime
