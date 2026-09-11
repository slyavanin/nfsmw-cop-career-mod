#include "pursuit/targeting_component.hpp"

#include "audio/audio_component.hpp"
#include "core/constants/core_constants.hpp"
#include "core/constants/numeric_constants.hpp"
#include "core/constants/platform_constants.hpp"
#include "core/game_memory.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/hud_component.hpp"
#include "nfs/cop_manager.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/constants/pursuit_constants.hpp"
#include "pursuit/pursuit_component.hpp"
#include "pursuit/types/pursuit_target.hpp"
#include "race/race_component.hpp"
#include "runtime/types/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <limits>

namespace cpa::runtime {

using PursuitTargetContext = cpa::PursuitTarget;
using cpa::nfs::IPursuitView;
using cpa::nfs::CAICopManager;
using cpa::nfs::IVehicleAIView;
using cpa::nfs::IVehicleView;

using namespace cpa::hooks;

bool TargetingComponent::DispatchNativeCopToSpeedingRacer(
        void* playerVehicle, void* playerSimable,
        PursuitTargetContext& offender) {
    if (!IsCurrentWorldTarget(offender)) {
        m_log(
            "pursuit dispatch cancelled: target invalidated before request");
        return false;
    }
    if (!m_pursuitComponent.PreparePolicePlayerRequest(
            playerVehicle, playerSimable)) {
        return false;
    }

    void* playerAi = IVehicleView(playerVehicle).GetAIVehiclePtr().GetNativeObject();
    if (!cpa::GameMemory::IsReadable(playerAi)) return false;
    if (m_pursuitComponent.Pursuit().GetSession().IsJoining() ||
        m_pursuitComponent.Pursuit().GetSession().IsActive() ||
        IPursuitView(m_pursuitComponent.Pursuit().NativePursuit()).IsValid() ||
        !m_pursuitComponent.ClearPlayerLocalOffenderPursuitLink(playerVehicle)) {
        return false;
    }

    const CAICopManager copManager =
        CAICopManager::Get();
    if (!copManager.AllowsNewPursuits()) {
        return false;
    }
    void* nativeRequest =
        copManager.GetPursuitRequestVehicle();
    if (nativeRequest &&
        nativeRequest != playerVehicle) {
        // Another native unit owns this one-frame request slot. Keep the
        // accepted offender queued and try again after the stock manager has
        // consumed it instead of overwriting another police request.
        return false;
    }

    void* nativeTarget =
        m_pursuitComponent.Pursuit().GetRequestTarget().Get();
    if (!cpa::GameMemory::IsReadable(nativeTarget)) {
        return false;
    }
    m_pursuitComponent.Player().GetPursuitAI().StartPatrol();
    m_pursuitComponent.Player().GetPursuitAI().pursuitTarget = nativeTarget;
    m_pursuitComponent.Player().GetPursuitAI().targetSimable = offender.simable;
    m_pursuitComponent.Player().GetPursuitAI().targetVehicle = offender.vehicle;
    m_pursuitComponent.Acquire(nativeTarget, offender.simable);
    if (!nfs::AITargetView(nativeTarget).IsActive() ||
        nfs::AITargetView(nativeTarget).GetSimable() != offender.simable) {
        return false;
    }

    // AICopManager's request contract is intentionally two-stage:
    // IPursuitAI::PursuitRequest returns the active personal target only while
    // the unit is still idle. SetAICopPursuitGoal cannot be used here because
    // it sets inPursuit=true before the manager reads the request, causing the
    // manager to consume the slot without creating AIPursuit. Arm the native
    // AITarget and let the stock manager call StartPursuit while adding this
    // request-side PlayerCar police unit to the pursuit.
    m_pursuitComponent.Pursuit().PlayerTarget() = nativeTarget;
    m_pursuitComponent.Pursuit().GetSession().BeginJoin(
        playerVehicle, offender.simable,
        GetTickCount(), offender.worldGeneration);
    m_pursuitComponent.Pursuit().NativeJoinFailed() = false;
    m_pursuitComponent.Pursuit().JoinFailureUntil() = 0;
    m_pursuitComponent.Pursuit().GetDiagnostics().m_bBrokerRearmed = false;
    m_pursuitComponent.Pursuit().GetDiagnostics().m_bBrokerDeferred = false;
    InterlockedExchangePointer(
        &m_pursuitComponent.Pursuit().PendingVehicle(),
        playerVehicle);
    if (!copManager.SetPursuitRequestVehicle(
            playerVehicle)) {
        m_pursuitComponent.Clear(nativeTarget);
        m_pursuitComponent.Pursuit().PlayerTarget() = nullptr;
        m_pursuitComponent.Pursuit().GetSession().FailJoin();
        InterlockedExchangePointer(
            &m_pursuitComponent.Pursuit().PendingVehicle(), nullptr);
        return false;
    }
    static constexpr std::size_t kLineCapacity = 192;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "PlayerCar target armed for native pursuit request: "
        "vehicle=%p target=%p active=1",
        playerVehicle, offender.simable);
    m_log(line);
    return true;
}

void* TargetingComponent::ResolveExistingPursuitForTarget(
        PursuitTargetContext& offender) {
    void* livePursuit =
        cpa::GameMemory::IsReadable(offender.vehicleAi)
            ? IVehicleAIView(offender.vehicleAi).GetPursuit().GetNativeObject()
            : nullptr;
    void* candidates[]{
        livePursuit,
        offender.pursuit,
    };
    for (void* pursuit : candidates) {
        if (!IPursuitView(pursuit).IsValid() ||
            nfs::AITargetView(IPursuitView(pursuit).GetTarget().GetNativeObject()).GetSimable() !=
                offender.simable ||
            cpa::nfs::IsCompletedPursuit(
                IPursuitView(pursuit).GetPursuitStatus(),
                IPursuitView(pursuit).IsPerpBusted())) {
            continue;
        }
        offender.pursuit = pursuit;
        return pursuit;
    }
    return nullptr;
}

bool TargetingComponent::JoinExistingPursuitTarget(
        void* playerVehicle, void* playerSimable,
        PursuitTargetContext& offender,
        DWORD now) {
    void* pursuit =
        ResolveExistingPursuitForTarget(offender);
    if (!pursuit ||
        !m_pursuitComponent.PreparePolicePlayerRequest(
            playerVehicle, playerSimable) ||
        m_pursuitComponent.Pursuit().GetSession().IsJoining() ||
        m_pursuitComponent.Pursuit().GetSession().IsActive() ||
        IPursuitView(m_pursuitComponent.Pursuit().NativePursuit()).IsValid() ||
        !m_pursuitComponent.ClearPlayerLocalOffenderPursuitLink(
            playerVehicle)) {
        return false;
    }

    void* pursuitTarget =
        IPursuitView(pursuit).GetTarget().GetNativeObject();
    if (!cpa::GameMemory::IsReadable(pursuitTarget) ||
        nfs::AITargetView(pursuitTarget).GetSimable() !=
            offender.simable) {
        return false;
    }

    auto& pursuitAi =
        m_pursuitComponent.Player().GetPursuitAI();
    pursuitAi.StartPatrol();
    pursuitAi.pursuitTarget = pursuitTarget;
    pursuitAi.targetSimable = offender.simable;
    pursuitAi.targetVehicle = offender.vehicle;
    m_pursuitComponent.Pursuit().GetSession().BeginJoin(
        playerVehicle, offender.simable,
        now, offender.worldGeneration);
    m_pursuitComponent.Pursuit().NativeJoinFailed() = false;
    m_pursuitComponent.Pursuit().JoinFailureUntil() = 0;
    InterlockedExchangePointer(
        &m_pursuitComponent.Pursuit().PendingVehicle(), nullptr);

    const bool added =
        IPursuitView(pursuit).AddVehicle(
            playerVehicle);
    m_pursuitComponent.AcceptNativePolicePlayerRegistration(
        pursuit, playerVehicle, added);
    const bool registered =
        added &&
        m_pursuitComponent.Pursuit().NativePursuit() == pursuit &&
        m_pursuitComponent.Pursuit().RegisteredVehicle() ==
            playerVehicle &&
        pursuitAi.inPursuit;
    if (!registered) {
        return false;
    }

    // Complete the hand-off on this gameplay frame. Radio promotion and
    // MusicFlow run later in the same tick, so neither subsystem observes
    // the detached gap or remains bound to the previous racer.
    m_pursuitComponent.SynchronizePolicePlayerPursuit(
        playerVehicle, now);
    if (!m_pursuitComponent.Pursuit().GetSession().OwnsPursuit(
            pursuit)) {
        return false;
    }

    static constexpr std::size_t kLineCapacity = 224;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "PlayerCar directly joined selected existing pursuit: "
        "pursuit=%p target=%p cops=%ld",
        pursuit, offender.simable,
        IPursuitView(pursuit).GetNumCops());
    m_log(line);
    return true;
}

void TargetingComponent::UpdateSpeedingRacerDetection(
        void* playerVehicle, void* playerSimable, DWORD now) {
    const bool pursuitKeyDown =
        (GetAsyncKeyState(
             m_config.m_nPursuitKey) & cpa::platform::KeyDownMask) != 0;
    const bool pursuitKeyPressed =
        pursuitKeyDown &&
        !m_pursuitComponent.Pursuit().GetDetection().m_bPursuitKeyWasDown;
    m_pursuitComponent.Pursuit().GetDetection().m_bPursuitKeyWasDown =
        pursuitKeyDown;

    if (!m_config.m_bSpeedDetectionEnabled ||
        m_audioComponent.IsGameAudioPaused()) {
        m_pursuitComponent.Pursuit().GetDetection().m_pSpeedingCandidate = nullptr;
        m_pursuitComponent.Pursuit().GetDetection().m_nCandidateWorldGeneration = 0;
        m_pursuitComponent.Pursuit().GetDetection().m_dwCandidateSince = 0;
        m_pursuitComponent.Pursuit().GetDetection().m_dwCandidateLastSeen = 0;
        m_pursuitComponent.Pursuit().GetDetection().m_pAcceptedOffender = nullptr;
        m_pursuitComponent.Pursuit().GetDetection().m_nAcceptedWorldGeneration = 0;
        m_pursuitComponent.Pursuit().GetSession().SelectCandidate(nullptr);
        return;
    }

    if (m_pursuitComponent.Pursuit().GetSession().HasJoinFailed()) {
        if (static_cast<LONG>(
                m_pursuitComponent.Pursuit().JoinFailureUntil() - now) > 0) {
            return;
        }
        m_pursuitComponent.Pursuit().GetSession().Reset();
        m_pursuitComponent.Pursuit().JoinFailureUntil() = 0;
    }

    if (m_pursuitComponent.Pursuit().GetSession().IsJoining() ||
        m_pursuitComponent.Pursuit().GetSession().IsActive() ||
        IPursuitView(m_pursuitComponent.Pursuit().NativePursuit()).IsValid()) {
        m_pursuitComponent.Pursuit().GetDetection().m_pSpeedingCandidate = nullptr;
        m_pursuitComponent.Pursuit().GetDetection().m_nCandidateWorldGeneration = 0;
        m_pursuitComponent.Pursuit().GetDetection().m_dwCandidateSince = 0;
        m_pursuitComponent.Pursuit().GetDetection().m_dwCandidateLastSeen = 0;
        m_pursuitComponent.Pursuit().GetDetection().m_pAcceptedOffender = nullptr;
        m_pursuitComponent.Pursuit().GetDetection().m_nAcceptedWorldGeneration = 0;
        return;
    }

    if (m_pursuitComponent.Pursuit().GetDetection().m_pAcceptedOffender) {
        auto* accepted =
            FindPursuitTarget(m_pursuitComponent.Pursuit().GetDetection().m_pAcceptedOffender);
        if (!accepted ||
            accepted->worldGeneration !=
                m_pursuitComponent.Pursuit().GetDetection().m_nAcceptedWorldGeneration ||
            accepted->arrestedInFreeRoam ||
            !IsCurrentWorldTarget(*accepted) ||
            IVehicleView(accepted->vehicle).GetAbsoluteSpeed() <
                m_config.m_fSpeedLimit) {
            m_log(
                "accepted speeding offender is no longer eligible");
            m_pursuitComponent.Pursuit().GetDetection().m_pAcceptedOffender = nullptr;
            m_pursuitComponent.Pursuit().GetDetection().m_nAcceptedWorldGeneration = 0;
        } else if (
            static_cast<LONG>(
                m_pursuitComponent.Pursuit().GetDetection().m_dwNextRequest - now) <= 0 &&
            DispatchNativeCopToSpeedingRacer(
                playerVehicle, playerSimable, *accepted)) {
            m_pursuitComponent.Pursuit().FocusTarget() = accepted->simable;
            m_pursuitComponent.Player().GetPursuitAI().canSeeTarget = true;
            m_pursuitComponent.Player().GetPursuitAI().targetSeenAt = now;
            m_pursuitComponent.Pursuit().GetDetection().m_dwNextRequest =
                now + m_config.m_dwPursuitRequestCooldown;
            m_pursuitComponent.Pursuit().GetDetection().m_pAcceptedOffender = nullptr;
            m_pursuitComponent.Pursuit().GetDetection().m_nAcceptedWorldGeneration = 0;
            m_pursuitComponent.Pursuit().GetDetection().m_pSpeedingCandidate = nullptr;
            m_pursuitComponent.Pursuit().GetDetection().m_nCandidateWorldGeneration = 0;
            m_pursuitComponent.Pursuit().GetDetection().m_dwCandidateSince = 0;
            m_pursuitComponent.Pursuit().GetDetection().m_dwCandidateLastSeen = 0;

            const int speedKph = static_cast<int>(
                IVehicleView(accepted->vehicle).GetAbsoluteSpeed() *
                    kKilometersPerHourPerMeterPerSecond +
                cpa::numeric::PositiveIntegerRoundingBias);
            const int distanceMeters = static_cast<int>(
                std::sqrt(
                    accepted->distanceToPlayerSquared) +
                cpa::numeric::PositiveIntegerRoundingBias);
            static constexpr std::size_t kLineCapacity = 224;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "H accepted; native police pursuit dispatched: "
                "target=%p race=%ld speed=%ld km/h distance=%ld m "
                "unit=%p",
                accepted->simable, accepted->raceIndex + 1,
                speedKph, distanceMeters,
                playerVehicle);
            m_log(line);
        }
        return;
    }

    PursuitTargetContext* best = nullptr;
    bool bestIsCurrentlyVisible = false;
    auto* tracked = FindPursuitTarget(m_pursuitComponent.Pursuit().GetDetection().m_pSpeedingCandidate);
    if (tracked &&
        tracked->worldGeneration ==
            m_pursuitComponent.Pursuit().GetDetection().m_nCandidateWorldGeneration &&
        !tracked->arrestedInFreeRoam &&
        IsCurrentWorldTarget(*tracked) &&
        IVehicleView(tracked->vehicle).GetAbsoluteSpeed() >=
            m_config.m_fSpeedLimit &&
        IsRacerDetected(playerVehicle, *tracked)) {
        // Do not switch between two nearby racers every refresh. Once a
        // violation is confirmed, retain that offender while it remains
        // observable; another racer is selected only after this one is lost.
        best = tracked;
        bestIsCurrentlyVisible = true;
    } else {
        float bestDistanceSquared = std::numeric_limits<float>::max();
        for (int i = 0; i < m_pursuitComponent.Pursuit().TargetCount(); ++i) {
            auto& target = m_pursuitComponent.Pursuit().GetTargets()[i];
            // The player may join an already active native pursuit. Only
            // reject the exact target already owned by this PlayerCar
            // session.
            const bool alreadyRegisteredTarget =
                IPursuitView(m_pursuitComponent.Pursuit().NativePursuit()).IsValid() &&
                nfs::AITargetView(IPursuitView(m_pursuitComponent.Pursuit().NativePursuit()).GetTarget().GetNativeObject()).GetSimable() ==
                        target.simable;
            if (alreadyRegisteredTarget ||
                target.arrestedInFreeRoam ||
                IVehicleView(target.vehicle).GetAbsoluteSpeed() <
                    m_config.m_fSpeedLimit ||
                !IsRacerDetected(playerVehicle, target)) {
                continue;
            }
            if (target.distanceToPlayerSquared <
                bestDistanceSquared) {
                best = &target;
                bestIsCurrentlyVisible = true;
                bestDistanceSquared =
                    target.distanceToPlayerSquared;
            }
        }
    }

    if (!best) {
        if (m_pursuitComponent.Pursuit().GetDetection().m_pSpeedingCandidate &&
            static_cast<DWORD>(
                now - m_pursuitComponent.Pursuit().GetDetection().m_dwCandidateLastSeen) <
                kSpeedingTargetLostGraceMs &&
            tracked &&
            !tracked->arrestedInFreeRoam &&
            IVehicleView(tracked->vehicle).GetAbsoluteSpeed() >=
                m_config.m_fSpeedLimit) {
            // A brief FOV/range miss must not make the action prompt and
            // target label alternate. Keep the confirmed offender actionable
            // long enough for a human pursuit-key press.
            best = tracked;
        } else {
            m_pursuitComponent.Pursuit().GetDetection().m_pSpeedingCandidate = nullptr;
            m_pursuitComponent.Pursuit().GetDetection().m_nCandidateWorldGeneration = 0;
            m_pursuitComponent.Pursuit().GetDetection().m_dwCandidateSince = 0;
            m_pursuitComponent.Pursuit().GetDetection().m_dwCandidateLastSeen = 0;
            m_pursuitComponent.Pursuit().GetSession().SelectCandidate(nullptr);
            return;
        }
    }
    if (m_pursuitComponent.Pursuit().GetDetection().m_pSpeedingCandidate != best->simable) {
        m_pursuitComponent.Pursuit().GetDetection().m_pSpeedingCandidate = best->simable;
        m_pursuitComponent.Pursuit().GetDetection().m_nCandidateWorldGeneration =
            best->worldGeneration;
        m_pursuitComponent.Pursuit().GetDetection().m_dwCandidateSince = now;
        m_pursuitComponent.Pursuit().GetDetection().m_dwCandidateLastSeen = now;
        m_pursuitComponent.Pursuit().GetSession().SelectCandidate(
            best->simable, best->worldGeneration);
        return;
    }
    if (bestIsCurrentlyVisible) {
        m_pursuitComponent.Pursuit().GetDetection().m_dwCandidateLastSeen = now;
    }
    if (static_cast<DWORD>(now - m_pursuitComponent.Pursuit().GetDetection().m_dwCandidateSince) <
        m_config.m_dwDetectionConfirmation) {
        return;
    }

    // Keep the action target stable while the prompt is visible. This also
    // makes multiple racers deterministic: H always selects the nearest
    // confirmed violation currently in the player's field of view.
    m_pursuitComponent.Pursuit().FocusTarget() = best->simable;
    if (pursuitKeyPressed &&
        static_cast<LONG>(
            m_pursuitComponent.Pursuit().GetDetection().m_dwNextRequest - now) <= 0) {
        m_pursuitComponent.Pursuit().GetDetection().m_pAcceptedOffender = best->simable;
        m_pursuitComponent.Pursuit().GetDetection().m_nAcceptedWorldGeneration =
            best->worldGeneration;
        m_log("H pressed for speeding offender");
    }
}

PursuitTargetContext* TargetingComponent::FindPursuitTarget(void* simable) {
    return m_pursuitComponent.Pursuit().FindTarget(simable);
}

}  // namespace cpa::runtime
