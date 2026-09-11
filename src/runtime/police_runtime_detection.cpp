#include "runtime/police_runtime.hpp"
#include "core/numeric_constants.hpp"

#include <cstddef>
#include <limits>
#include "core/platform_constants.hpp"
#include "runtime/runtime_constants.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace cpa::runtime {

using namespace cpa::hooks;

bool PoliceRuntime::DispatchNativeCopToSpeedingRacer(
        void* playerVehicle, void* playerSimable,
        PursuitTargetContext& offender) {
    if (!IsCurrentWorldTarget(offender)) {
        DebugWrite(
            "pursuit dispatch cancelled: target invalidated before request");
        return false;
    }
    if (!PreparePolicePlayerRequest(
            playerVehicle, playerSimable)) {
        return false;
    }

    void* playerAi = IVehicleView(playerVehicle).GetAIVehiclePtr().GetNativeObject();
    if (!IsReadable(playerAi)) return false;
    if (m_pursuit.GetSession().IsJoining() ||
        m_pursuit.GetSession().IsActive() ||
        IPursuitView(m_pursuit.NativePursuit()).IsValid() ||
        !ClearPlayerLocalOffenderPursuitLink(playerVehicle)) {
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
        m_pursuit.GetRequestTarget().Get();
    if (!IsReadable(nativeTarget)) {
        return false;
    }
    m_player.GetPursuitAI().StartPatrol();
    m_player.GetPursuitAI().pursuitTarget = nativeTarget;
    m_player.GetPursuitAI().targetSimable = offender.simable;
    m_player.GetPursuitAI().targetVehicle = offender.vehicle;
    Acquire(nativeTarget, offender.simable);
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
    m_pursuit.PlayerTarget() = nativeTarget;
    m_pursuit.GetSession().BeginJoin(
        playerVehicle, offender.simable,
        GetTickCount(), offender.worldGeneration);
    m_pursuit.NativeJoinFailed() = false;
    m_pursuit.JoinFailureUntil() = 0;
    m_pursuit.GetDiagnostics().m_bBrokerRearmed = false;
    m_pursuit.GetDiagnostics().m_bBrokerDeferred = false;
    InterlockedExchangePointer(
        &m_pursuit.PendingVehicle(),
        playerVehicle);
    if (!copManager.SetPursuitRequestVehicle(
            playerVehicle)) {
        Clear(nativeTarget);
        m_pursuit.PlayerTarget() = nullptr;
        m_pursuit.GetSession().FailJoin();
        InterlockedExchangePointer(
            &m_pursuit.PendingVehicle(), nullptr);
        return false;
    }
    static constexpr std::size_t kLineCapacity = 192;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "PlayerCar target armed for native pursuit request: "
        "vehicle=%p target=%p active=1",
        playerVehicle, offender.simable);
    DebugWrite(line);
    return true;
}

void* PoliceRuntime::ResolveExistingPursuitForTarget(
        PursuitTargetContext& offender) {
    void* livePursuit =
        IsReadable(offender.vehicleAi)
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

bool PoliceRuntime::JoinExistingPursuitTarget(
        void* playerVehicle, void* playerSimable,
        PursuitTargetContext& offender,
        DWORD now) {
    void* pursuit =
        ResolveExistingPursuitForTarget(offender);
    if (!pursuit ||
        !PreparePolicePlayerRequest(
            playerVehicle, playerSimable) ||
        m_pursuit.GetSession().IsJoining() ||
        m_pursuit.GetSession().IsActive() ||
        IPursuitView(m_pursuit.NativePursuit()).IsValid() ||
        !ClearPlayerLocalOffenderPursuitLink(
            playerVehicle)) {
        return false;
    }

    void* pursuitTarget =
        IPursuitView(pursuit).GetTarget().GetNativeObject();
    if (!IsReadable(pursuitTarget) ||
        nfs::AITargetView(pursuitTarget).GetSimable() !=
            offender.simable) {
        return false;
    }

    auto& pursuitAi =
        m_player.GetPursuitAI();
    pursuitAi.StartPatrol();
    pursuitAi.pursuitTarget = pursuitTarget;
    pursuitAi.targetSimable = offender.simable;
    pursuitAi.targetVehicle = offender.vehicle;
    m_pursuit.GetSession().BeginJoin(
        playerVehicle, offender.simable,
        now, offender.worldGeneration);
    m_pursuit.NativeJoinFailed() = false;
    m_pursuit.JoinFailureUntil() = 0;
    InterlockedExchangePointer(
        &m_pursuit.PendingVehicle(), nullptr);

    const bool added =
        IPursuitView(pursuit).AddVehicle(
            playerVehicle);
    AcceptNativePolicePlayerRegistration(
        pursuit, playerVehicle, added);
    const bool registered =
        added &&
        m_pursuit.NativePursuit() == pursuit &&
        m_pursuit.RegisteredVehicle() ==
            playerVehicle &&
        pursuitAi.inPursuit;
    if (!registered) {
        return false;
    }

    // Complete the hand-off on this gameplay frame. Radio promotion and
    // MusicFlow run later in the same tick, so neither subsystem observes
    // the detached gap or remains bound to the previous racer.
    SynchronizePolicePlayerPursuit(
        playerVehicle, now);
    if (!m_pursuit.GetSession().OwnsPursuit(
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
    DebugWrite(line);
    return true;
}

void PoliceRuntime::UpdateSpeedingRacerDetection(
        void* playerVehicle, void* playerSimable, DWORD now) {
    const bool pursuitKeyDown =
        (GetAsyncKeyState(
             m_config.m_nPursuitKey) & cpa::platform::KeyDownMask) != 0;
    const bool pursuitKeyPressed =
        pursuitKeyDown &&
        !m_pursuit.GetDetection().m_bPursuitKeyWasDown;
    m_pursuit.GetDetection().m_bPursuitKeyWasDown =
        pursuitKeyDown;

    if (!m_config.m_bSpeedDetectionEnabled ||
        IsGameAudioPaused()) {
        m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
        m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
        m_pursuit.GetDetection().m_dwCandidateSince = 0;
        m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;
        m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
        m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
        m_pursuit.GetSession().SelectCandidate(nullptr);
        return;
    }

    if (m_pursuit.GetSession().HasJoinFailed()) {
        if (static_cast<LONG>(
                m_pursuit.JoinFailureUntil() - now) > 0) {
            return;
        }
        m_pursuit.GetSession().Reset();
        m_pursuit.JoinFailureUntil() = 0;
    }

    if (m_pursuit.GetSession().IsJoining() ||
        m_pursuit.GetSession().IsActive() ||
        IPursuitView(m_pursuit.NativePursuit()).IsValid()) {
        m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
        m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
        m_pursuit.GetDetection().m_dwCandidateSince = 0;
        m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;
        m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
        m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
        return;
    }

    if (m_pursuit.GetDetection().m_pAcceptedOffender) {
        auto* accepted =
            FindPursuitTarget(m_pursuit.GetDetection().m_pAcceptedOffender);
        if (!accepted ||
            accepted->worldGeneration !=
                m_pursuit.GetDetection().m_nAcceptedWorldGeneration ||
            accepted->arrestedInFreeRoam ||
            !IsCurrentWorldTarget(*accepted) ||
            IVehicleView(accepted->vehicle).GetAbsoluteSpeed() <
                m_config.m_fSpeedLimit) {
            DebugWrite(
                "accepted speeding offender is no longer eligible");
            m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
            m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
        } else if (
            static_cast<LONG>(
                m_pursuit.GetDetection().m_dwNextRequest - now) <= 0 &&
            DispatchNativeCopToSpeedingRacer(
                playerVehicle, playerSimable, *accepted)) {
            m_pursuit.FocusTarget() = accepted->simable;
            m_player.GetPursuitAI().canSeeTarget = true;
            m_player.GetPursuitAI().targetSeenAt = now;
            m_pursuit.GetDetection().m_dwNextRequest =
                now + m_config.m_dwPursuitRequestCooldown;
            m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
            m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
            m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
            m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
            m_pursuit.GetDetection().m_dwCandidateSince = 0;
            m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;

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
            DebugWrite(line);
        }
        return;
    }

    PursuitTargetContext* best = nullptr;
    bool bestIsCurrentlyVisible = false;
    auto* tracked = FindPursuitTarget(m_pursuit.GetDetection().m_pSpeedingCandidate);
    if (tracked &&
        tracked->worldGeneration ==
            m_pursuit.GetDetection().m_nCandidateWorldGeneration &&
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
        for (int i = 0; i < m_pursuit.TargetCount(); ++i) {
            auto& target = m_pursuit.GetTargets()[i];
            // The player may join an already active native pursuit. Only
            // reject the exact target already owned by this PlayerCar
            // session.
            const bool alreadyRegisteredTarget =
                IPursuitView(m_pursuit.NativePursuit()).IsValid() &&
                nfs::AITargetView(IPursuitView(m_pursuit.NativePursuit()).GetTarget().GetNativeObject()).GetSimable() ==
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
        if (m_pursuit.GetDetection().m_pSpeedingCandidate &&
            static_cast<DWORD>(
                now - m_pursuit.GetDetection().m_dwCandidateLastSeen) <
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
            m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
            m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
            m_pursuit.GetDetection().m_dwCandidateSince = 0;
            m_pursuit.GetDetection().m_dwCandidateLastSeen = 0;
            m_pursuit.GetSession().SelectCandidate(nullptr);
            return;
        }
    }
    if (m_pursuit.GetDetection().m_pSpeedingCandidate != best->simable) {
        m_pursuit.GetDetection().m_pSpeedingCandidate = best->simable;
        m_pursuit.GetDetection().m_nCandidateWorldGeneration =
            best->worldGeneration;
        m_pursuit.GetDetection().m_dwCandidateSince = now;
        m_pursuit.GetDetection().m_dwCandidateLastSeen = now;
        m_pursuit.GetSession().SelectCandidate(
            best->simable, best->worldGeneration);
        return;
    }
    if (bestIsCurrentlyVisible) {
        m_pursuit.GetDetection().m_dwCandidateLastSeen = now;
    }
    if (static_cast<DWORD>(now - m_pursuit.GetDetection().m_dwCandidateSince) <
        m_config.m_dwDetectionConfirmation) {
        return;
    }

    // Keep the action target stable while the prompt is visible. This also
    // makes multiple racers deterministic: H always selects the nearest
    // confirmed violation currently in the player's field of view.
    m_pursuit.FocusTarget() = best->simable;
    if (pursuitKeyPressed &&
        static_cast<LONG>(
            m_pursuit.GetDetection().m_dwNextRequest - now) <= 0) {
        m_pursuit.GetDetection().m_pAcceptedOffender = best->simable;
        m_pursuit.GetDetection().m_nAcceptedWorldGeneration =
            best->worldGeneration;
        DebugWrite("H pressed for speeding offender");
    }
}

PursuitTargetContext* PoliceRuntime::FindPursuitTarget(void* simable) {
    return m_pursuit.FindTarget(simable);
}

}  // namespace cpa::runtime
