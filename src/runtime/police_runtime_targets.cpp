#include "runtime/police_runtime.hpp"
#include <limits>

#include <cstddef>
#include "core/platform_constants.hpp"
#include "nfs/perpetrator.hpp"
#include "runtime/runtime_constants.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace cpa::runtime {

using namespace cpa::hooks;

void PoliceRuntime::ObservePoliceRacePursuitContinuation() {
    if (!PoliceArrestRaceActive() ||
        (!m_pursuit.GetSession().IsActive() &&
         !m_pursuit.GetSession().IsJoining())) {
        return;
    }

    void* targetSimable =
        m_pursuit.GetSession().IsActive()
            ? m_pursuit.GetSession().activeTarget
            : m_pursuit.GetSession().candidateTarget;
    if (!IsReadable(targetSimable)) {
        return;
    }
    const IVehicleView vehicle =
        ISimableView(targetSimable).GetVehicle();
    if (!vehicle.IsValid()) {
        return;
    }
    const PursuitTargetContext* target =
        FindPursuitTarget(targetSimable);
    const Vector3* position = vehicle.GetPosition();
    m_pursuitContinuation.Observe(
        targetSimable,
        vehicle.GetVehicleName(),
        target ? target->raceIndex : -1,
        position ? &position->x : nullptr,
        m_player.GetPursuitAI().canSeeTarget,
        m_player.GetPursuitAI().
            withinEngagementRadius);
}

bool PoliceRuntime::SuspendPoliceRacePursuit(
        EPolicePursuitTransitionReason reason,
        DWORD now) {
    ObservePoliceRacePursuitContinuation();
    if (!m_pursuitContinuation.Suspend(
            reason,
            m_lifecycle.GetWorldGeneration(),
            now)) {
        return false;
    }

    DebugWrite(
        reason ==
                EPolicePursuitTransitionReason::
                    RaceCompleted
            ? "police pursuit suspended across race results"
            : "police pursuit suspended across race exit");
    return true;
}

PursuitTargetContext*
    PoliceRuntime::ResolveContinuedPursuitTarget() {
    if (!m_pursuitContinuation.IsResolving()) {
        return nullptr;
    }

    const auto& snapshot =
        m_pursuitContinuation.GetSnapshot();
    PursuitTargetContext* best = nullptr;
    float bestDistanceSquared =
        std::numeric_limits<float>::max();
    const Vector3 previousPosition{
        snapshot.m_fPositionX,
        snapshot.m_fPositionY,
        snapshot.m_fPositionZ};
    for (int index = 0;
         index < m_pursuit.TargetCount();
         ++index) {
        auto& target =
            m_pursuit.GetTargets()[index];
        if (!IsCurrentWorldTarget(target)) {
            continue;
        }
        const IVehicleView vehicle(target.vehicle);
        const Vector3* position =
            vehicle.GetPosition();
        if (!m_pursuitContinuation.Matches(
                target.simable,
                vehicle.GetVehicleName(),
                position ? &position->x : nullptr,
                kPursuitContinuationResolveRangeMeters *
                    kPursuitContinuationResolveRangeMeters)) {
            continue;
        }
        if (target.simable ==
            snapshot.m_pTransientSimable) {
            return &target;
        }
        const float distanceSquared =
            snapshot.m_bHasPosition && position
                ? DistanceSquared(
                      previousPosition,
                      *position)
                : target.distanceToPlayerSquared;
        if (!best ||
            distanceSquared < bestDistanceSquared) {
            best = &target;
            bestDistanceSquared = distanceSquared;
        }
    }
    return best;
}

bool PoliceRuntime::UpdateContinuedPursuit(
        void* playerVehicle,
        void* playerSimable,
        DWORD now) {
    const GRaceStatusView raceStatus =
        GRaceStatusView::Get();
    if (!raceStatus.IsFreeroam() ||
        !m_pursuitContinuation.IsPending()) {
        return false;
    }

    if (m_pursuitContinuation.IsSuspended()) {
        // A post-race frontend can replace the gameplay HUD without
        // exposing an intermediate loading tick. Treat the first driving
        // Free Roam tick as a new logical world even when PlayerCar kept
        // the same native address.
        if (!m_pursuitContinuation.BeginResolve(
                m_lifecycle.GetWorldGeneration(),
                now)) {
            return true;
        }
        SetPolicePlayerMinimapClassification(true);
        DebugWrite(
            "resolving suspended police pursuit in Free Roam");
    }

    if (m_pursuitContinuation.IsJoinPending()) {
        void* continuedTarget =
            m_pursuitContinuation.GetSnapshot().
                m_pResolvedSimable;
        if (m_pursuit.GetSession().IsActive() &&
            m_pursuitContinuation.IsJoinedTarget(
                m_pursuit.GetSession().activeTarget)) {
            m_pursuitContinuation.Complete();
            DebugWrite(
                "police pursuit continued after race transition");
            return false;
        }
        if (m_pursuit.GetSession().HasJoinFailed() ||
            m_pursuit.NativeJoinFailed()) {
            if (static_cast<LONG>(
                    m_pursuit.JoinFailureUntil() -
                    now) > 0) {
                return true;
            }
            m_pursuit.GetSession().Reset();
            m_pursuit.NativeJoinFailed() = false;
            m_pursuit.JoinFailureUntil() = 0;
            m_pursuitContinuation.ReturnToResolve();
            DebugWrite(
                "retrying continued police pursuit join");
        } else if (
            !m_pursuit.GetSession().IsJoining() &&
            (!m_pursuit.GetSession().IsActive() ||
             m_pursuit.GetSession().activeTarget !=
                 continuedTarget)) {
            m_pursuitContinuation.ReturnToResolve();
        } else {
            return true;
        }
    }

    if (m_pursuitContinuation.HasResolveTimedOut(
            now,
            kPursuitContinuationResolveTimeoutMs)) {
        m_pursuitContinuation.Reset();
        DebugWrite(
            "continued police pursuit cancelled: "
            "suspect did not enter Free Roam world");
        return false;
    }

    PursuitTargetContext* target =
        ResolveContinuedPursuitTarget();
    if (!target) {
        return true;
    }

    m_pursuit.FocusTarget() = target->simable;
    m_pursuit.GetDetection().
        m_pAcceptedOffender = nullptr;
    m_pursuit.GetDetection().
        m_nAcceptedWorldGeneration = 0;
    if (!DispatchNativeCopToSpeedingRacer(
            playerVehicle,
            playerSimable,
            *target)) {
        return true;
    }
    m_pursuitContinuation.MarkJoinPending(
        target->simable);
    m_hud.GetState().m_szStatusText[0] = '\0';
    DebugWrite(
        "continued suspect dispatched to PlayerCar "
        "without a new manual request");
    return true;
}

bool PoliceRuntime::IsSelectablePursuitTarget(
        const PursuitTargetContext& target,
        bool policeRace) {
    if (target.arrestedInFreeRoam ||
        !IsCurrentWorldTarget(target)) {
        return false;
    }

    if (policeRace) {
        if (IsResolvedRaceOpponent(target.simable)) {
            return false;
        }
        if (!IPursuitView(target.pursuit).IsValid()) {
            return true;
        }
        if (nfs::AITargetView(IPursuitView(target.pursuit).GetTarget().GetNativeObject()).GetSimable() !=
                target.simable ||
            cpa::nfs::IsCompletedPursuit(
                IPursuitView(target.pursuit).GetPursuitStatus(),
                IPursuitView(target.pursuit).IsPerpBusted())) {
            return false;
        }

        // After PlayerCar detaches, AIVehicle can retain the old
        // AIPursuit pointer for several manager ticks even though its
        // contingent is empty. AICopManager will not consume a new-player
        // request against that orphan and the switch otherwise waits for
        // the full join timeout. Skip it until the manager recycles the
        // task or another native cop makes the pursuit joinable again.
        return IPursuitView(target.pursuit).GetNumCops() > 0;
    }

    if (!IPursuitView(target.pursuit).IsValid() ||
        nfs::AITargetView(IPursuitView(target.pursuit).GetTarget().GetNativeObject()).GetSimable() !=
            target.simable) {
        return false;
    }
    return !cpa::nfs::IsCompletedPursuit(
        IPursuitView(target.pursuit).GetPursuitStatus(),
        IPursuitView(target.pursuit).IsPerpBusted());
}

PursuitTargetContext* PoliceRuntime::SelectNextPursuitTarget(
        bool policeRace) {
    const int targetCount = m_pursuit.TargetCount();
    if (targetCount < kMinimumTargetsForSwitch) {
        return nullptr;
    }

    void* anchor =
        m_pursuit.GetTargetSelector().HasRequest()
            ? m_pursuit.GetTargetSelector().
                  GetRequestedTarget()
            : m_pursuit.GetSession().activeTarget;
    int anchorIndex = -1;
    for (int i = 0; i < targetCount; ++i) {
        if (m_pursuit.GetTargets()[i].simable == anchor) {
            anchorIndex = i;
            break;
        }
    }

    for (int offset = 1; offset <= targetCount; ++offset) {
        const int index =
            (anchorIndex + offset + targetCount) %
            targetCount;
        auto& target = m_pursuit.GetTargets()[index];
        if (target.simable !=
                m_pursuit.GetSession().activeTarget &&
            IsSelectablePursuitTarget(
                target, policeRace)) {
            return &target;
        }
    }
    return nullptr;
}

void PoliceRuntime::RestorePreviousPursuitTarget(
        void* playerVehicle,
        void* playerSimable,
        void* previousTarget,
        bool policeRace) {
    auto* previous =
        FindPursuitTarget(previousTarget);
    if (!previous ||
        !IsSelectablePursuitTarget(
            *previous, policeRace) ||
        !(ResolveExistingPursuitForTarget(*previous)
              ? JoinExistingPursuitTarget(
                    playerVehicle,
                    playerSimable,
                    *previous,
                    GetTickCount())
              : DispatchNativeCopToSpeedingRacer(
                    playerVehicle,
                    playerSimable,
                    *previous))) {
        DebugWrite(
            "police-player target switch rollback "
            "could not restore previous pursuit");
        return;
    }

    m_pursuit.FocusTarget() = previousTarget;
    DebugWrite(
        "police-player target switch rolled back "
        "to previous pursuit");
}

void PoliceRuntime::UpdatePursuitTargetSelection(
        void* playerVehicle,
        void* playerSimable,
        bool policeRace,
        DWORD now) {
    auto& selector =
        m_pursuit.GetTargetSelector();
    const bool keyDown =
        m_config.m_nNextTargetKey > 0 &&
        (GetAsyncKeyState(
             m_config.m_nNextTargetKey) &
         cpa::platform::KeyDownMask) != 0;
    const bool keyPressed =
        selector.ObserveNextKey(keyDown);

    if (IsGameAudioPaused()) {
        return;
    }

    if (keyPressed && !selector.HasRequest()) {
        if (!m_pursuit.GetSession().IsActive() ||
            !PlayerPursuitPresentationActive()) {
            DebugWrite(
                "target switch ignored outside an "
                "active police pursuit");
        } else if (
            auto* nextTarget =
                SelectNextPursuitTarget(
                    policeRace)) {
            void* previousTarget =
                m_pursuit.GetSession().activeTarget;
            if (selector.RequestSwitch(
                    previousTarget,
                    nextTarget->simable,
                    now)) {
                m_world.m_dwSuppressLostVisualUntil =
                    now + kLostVisualHandoffSuppressionMs;
                static constexpr std::size_t kLineCapacity = 192;
                char line[kLineCapacity]{};
                wsprintfA(
                    line,
                    "police-player target switch requested: "
                    "previous=%p next=%p",
                    previousTarget,
                    nextTarget->simable);
                DebugWrite(line);
            }
        } else {
            DebugWrite(
                "target switch ignored: no other "
                "eligible pursued racer");
        }
    }

    if (!selector.HasRequest()) {
        return;
    }
    if (!m_pursuit.GetSession().IsActive()) {
        if (!selector.IsInProgress()) {
            selector.CancelSwitch();
        }
        return;
    }
    if (selector.IsInProgress()) {
        return;
    }
    if (static_cast<DWORD>(
            now - selector.GetRequestedAt()) >
        kTargetSwitchRequestTimeoutMs) {
        selector.CancelSwitch();
        DebugWrite(
            "police-player target switch request timed out");
        return;
    }

    auto* requested = FindPursuitTarget(
        selector.GetRequestedTarget());
    if (!requested ||
        !IsSelectablePursuitTarget(
            *requested, policeRace)) {
        selector.CancelSwitch();
        DebugWrite(
            "police-player target switch cancelled: "
            "requested racer is no longer eligible");
        return;
    }

    void* existingPursuit =
        ResolveExistingPursuitForTarget(
            *requested);
    const CAICopManager copManager =
        CAICopManager::Get();
    void* nativeRequest =
        copManager.GetPursuitRequestVehicle();
    if (!existingPursuit &&
        (!copManager.AllowsNewPursuits() ||
         (nativeRequest &&
          nativeRequest != playerVehicle))) {
        // Preserve the old pursuit until the stock one-frame request
        // slot becomes available. This prevents a visible patrol gap.
        return;
    }
    if (!PreparePolicePlayerRequest(
            playerVehicle, playerSimable)) {
        selector.CancelSwitch();
        return;
    }

    void* previousTarget =
        selector.GetPreviousTarget();
    void* previousPursuit =
        m_pursuit.NativePursuit();
    m_pursuit.GetRadio().BeginTargetSwitch(
        previousPursuit, now);
    m_pursuit.GetBullhorn().Clear();
    m_pursuit.GetDiagnostics().
        m_pRadioPromotedPursuit = nullptr;
    m_pursuit.GetDiagnostics().
        m_pRadioPromotionFailure = nullptr;
    m_pursuit.GetDiagnostics().
        m_pBullhornFailure = nullptr;
    ResetBustedAiStopState();
    DetachPlayerFromPursuit(true);
    selector.MarkDispatched();

    const bool dispatched =
        existingPursuit
            ? JoinExistingPursuitTarget(
                  playerVehicle,
                  playerSimable,
                  *requested,
                  now)
            : DispatchNativeCopToSpeedingRacer(
                  playerVehicle,
                  playerSimable,
                  *requested);
    if (!dispatched) {
        copManager.ClearPursuitRequestVehicleIf(
            playerVehicle);
        InterlockedExchangePointer(
            &m_pursuit.PendingVehicle(), nullptr);
        DetachPlayerFromPursuit();
        selector.CancelSwitch();
        RestorePreviousPursuitTarget(
            playerVehicle,
            playerSimable,
            previousTarget,
            policeRace);
        DebugWrite(
            "police-player target switch dispatch failed");
        return;
    }

    m_hud.GetState().m_szStatusText[0] = '\0';
    DebugWrite(
        "police-player detached from previous pursuit "
        "and dispatched to selected target");
}

void PoliceRuntime::RefreshPursuitTargets(
        void* playerVehicle, void* playerSimable) {
    PursuitTargetContext refreshed[kMaxRaceEntries]{};
    int refreshedCount = 0;
    const std::uint32_t worldGeneration =
        m_lifecycle.GetWorldGeneration();
    const GRaceStatusView race = GRaceStatusView::Get();
    if (!race.IsValid()) {
        m_pursuit.TargetCount() = 0;
        m_pursuit.FocusTarget() = nullptr;
        return;
    }
    const IVehicleView player(playerVehicle);
    const Vector3* playerPosition =
        player.GetPosition();
    const int count = race.GetRacerCount();
    for (int i = 0; i < count; ++i) {
        const auto racer = race.GetRacer(i);
        void* simable = racer.GetSimable();
        if (!simable || simable == playerSimable) continue;
        const IVehicleView vehicle =
            ISimableView(simable).GetVehicle();
        if (!vehicle.IsValid() ||
            !vehicle.IsActive() ||
            vehicle.IsDestroyed() ||
            (!racer.IsAvailablePursuitTarget() && !racer.IsBusted() &&
             !m_race.IsArrestedOpponent(race.GetParameters(), simable)) ||
            m_race.IsFinishedOpponent(
                race.GetParameters(), simable)) {
            continue;
        }
        auto& target = refreshed[refreshedCount++];
        target.simable = simable;
        target.vehicle = vehicle.GetNativeObject();
        target.worldGeneration = worldGeneration;
        target.source = EPursuitTargetSource::Race;
        const auto* previous = PreviousTarget(
            simable, target.vehicle,
            worldGeneration);
        if (previous) {
            target.arrestedInFreeRoam = previous->arrestedInFreeRoam;
            target.arrestedAt = previous->arrestedAt;
            target.despawnRequested = previous->despawnRequested;
            target.arrestStopApplied = previous->arrestStopApplied;
            target.arrestPhysicsApplied = previous->arrestPhysicsApplied;
            target.nextArrestStopEnforcement = previous->nextArrestStopEnforcement;
        }
        target.stableRefreshCount =
            previous &&
                    previous->source ==
                        EPursuitTargetSource::Race
                ? previous->stableRefreshCount + 1u
                : 1u;
        if (previous && previous->source == EPursuitTargetSource::Race)
            target.lastPursuitHeat = previous->lastPursuitHeat;
        target.raceIndex = i;
        const IVehicleAIView ai = vehicle.GetAIVehiclePtr();
        target.vehicleAi = ai.GetNativeObject();
        target.pursuit =
            ai.GetPursuit().GetNativeObject();
        const Vector3* position =
            vehicle.GetPosition();
        if (playerPosition && position) {
            target.distanceToPlayerSquared =
                DistanceSquared(*playerPosition, *position);
        }
    }

    for (int i = 0; i < kMaxRaceEntries; ++i) {
        m_pursuit.GetTargets()[i] =
            i < refreshedCount
                ? refreshed[i]
                : PursuitTargetContext{};
    }
    m_pursuit.TargetCount() = refreshedCount;

    if (!FindPursuitTarget(m_pursuit.FocusTarget())) {
        if (m_pursuit.FocusTarget()) {
            DebugWrite(
                "focus racer left the pursuit; selecting another");
        }
        m_pursuit.FocusTarget() = nullptr;
        float nearest = std::numeric_limits<float>::max();
        for (int i = 0; i < m_pursuit.TargetCount(); ++i) {
            if (m_pursuit.GetTargets()[i].distanceToPlayerSquared < nearest) {
                nearest =
                    m_pursuit.GetTargets()[i].distanceToPlayerSquared;
                m_pursuit.FocusTarget() = m_pursuit.GetTargets()[i].simable;
            }
        }
        if (m_pursuit.FocusTarget()) {
            DebugWrite(
                "selected stable AI racer as HUD pursuit focus");
        }
    }
}

void* PoliceRuntime::SelectStableRacer(void* playerVehicle) {
    if (FindPursuitTarget(m_pursuit.FocusTarget())) return m_pursuit.FocusTarget();
    RefreshPursuitTargets(playerVehicle, PlayerSimable());
    return m_pursuit.FocusTarget();
}

game::ActiveVehicleAudioComponent** PoliceRuntime::ActiveVehicleComponents(
        int* countOut) {
    if (countOut) *countOut = 0;
    auto* listSlot = reinterpret_cast<std::uintptr_t*>(
        Rebase(
            game::address::global::ActiveVehicleAudioComponents));
    auto* countSlot = reinterpret_cast<int*>(
        Rebase(
            game::address::global::ActiveVehicleAudioComponentCount));
    if (!IsReadable(listSlot) || !IsReadable(countSlot)) return nullptr;
    const int count = *countSlot;
    auto** components =
        reinterpret_cast<game::ActiveVehicleAudioComponent**>(*listSlot);
    if (!components || count <= 0 ||
        count > kMaxActiveVehicleComponents ||
        !IsReadable(
            components,
            static_cast<std::size_t>(count) * sizeof(void*))) {
        return nullptr;
    }
    if (countOut) *countOut = count;
    return components;
}

bool PoliceRuntime::IsTargetPresentInCurrentComponents(
        const PursuitTargetContext& target) {
    if (!target.simable || !target.vehicle) {
        return false;
    }
    int componentCount = 0;
    auto** components =
        ActiveVehicleComponents(&componentCount);
    for (int index = 0;
         components && index < componentCount;
         ++index) {
        auto* component = components[index];
        if (!IsReadable(
                component,
                game::ActiveVehicleAudioComponent::
                    MinimumReadableSize)) {
            continue;
        }
        auto* body = component->Vehicle();
        if (!IsReadable(
                body,
                game::PhysicsVehicle::MinimumReadableSize) ||
            body->Simable() != target.simable) {
            continue;
        }

        // Only dereference Simable after an active world component has
        // proved that the address belongs to this generation.
        const IVehicleView liveVehicle =
            ISimableView(target.simable).GetVehicle();
        return liveVehicle.IsValid() &&
            liveVehicle.GetNativeObject() == target.vehicle &&
            liveVehicle.IsActive() &&
            !liveVehicle.IsDestroyed();
    }
    return false;
}

bool PoliceRuntime::IsCurrentWorldTarget(
        const PursuitTargetContext& target,
        bool requireStable) {
    if (target.worldGeneration == 0 ||
        target.worldGeneration !=
            m_lifecycle.GetWorldGeneration() ||
        target.source == EPursuitTargetSource::Unknown ||
        (requireStable &&
         target.source == EPursuitTargetSource::FreeRoam &&
         target.stableRefreshCount <
             kStableFreeRoamTargetRefreshes)) {
        return false;
    }
    return IsTargetPresentInCurrentComponents(target);
}

const PursuitTargetContext* PoliceRuntime::PreviousTarget(
        void* simable, void* vehicle,
        std::uint32_t worldGeneration) {
    auto* previous = FindPursuitTarget(simable);
    return previous && previous->vehicle == vehicle &&
            previous->worldGeneration == worldGeneration
        ? previous
        : nullptr;
}

bool PoliceRuntime::VehicleCanBePursued(void* vehicle) {
    return IVehicleView(vehicle).FindInterface(
               game::address::function::
                   GetPerpetratorInterfaceHandle) != nullptr;
}

void PoliceRuntime::RefreshFreeRoamTargets(
        void* playerVehicle, void* playerSimable) {
    PursuitTargetContext refreshed[kMaxRaceEntries]{};
    int refreshedCount = 0;
    const DWORD now = GetTickCount();
    const std::uint32_t worldGeneration =
        m_lifecycle.GetWorldGeneration();
    int componentCount = 0;
    auto** components =
        ActiveVehicleComponents(&componentCount);
    const Vector3* playerPosition =
        IVehicleView(playerVehicle).GetPosition();
    for (int i = 0;
         components && i < componentCount &&
         refreshedCount < kMaxRaceEntries;
         ++i) {
        auto* component = components[i];
        if (!IsReadable(
                component,
                game::ActiveVehicleAudioComponent::
                    MinimumReadableSize)) {
            continue;
        }
        auto* body = component->Vehicle();
        if (!IsReadable(
                body,
                game::PhysicsVehicle::MinimumReadableSize)) {
            continue;
        }
        void* simable = body->Simable();
        if (!simable || simable == playerSimable) continue;
        bool duplicate = false;
        for (int j = 0; j < refreshedCount; ++j) {
            if (refreshed[j].simable == simable) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) continue;

        const IVehicleView vehicle =
            ISimableView(simable).GetVehicle();
        const auto* previous = PreviousTarget(
            simable, vehicle.GetNativeObject(), worldGeneration);
        const bool retainedArrest = previous && previous->arrestedInFreeRoam;
        if (!vehicle.IsValid() ||
            !vehicle.IsActive() ||
            vehicle.IsDestroyed() ||
            vehicle.IsPoliceVehicle() ||
            (!retainedArrest && !VehicleCanBePursued(
                vehicle.GetNativeObject()))) {
            continue;
        }
        auto& target = refreshed[refreshedCount];
        target.simable = simable;
        target.vehicle = vehicle.GetNativeObject();
        target.worldGeneration = worldGeneration;
        target.source = EPursuitTargetSource::FreeRoam;
        const bool sameFreeRoamTarget =
            previous &&
            previous->source ==
                EPursuitTargetSource::FreeRoam;
        target.stableRefreshCount =
            sameFreeRoamTarget
                ? previous->stableRefreshCount + 1u
                : 1u;
        if (previous) {
            target.lastPursuitHeat = previous->lastPursuitHeat;
            target.arrestedInFreeRoam =
                previous->arrestedInFreeRoam;
            target.arrestStopApplied =
                previous->arrestStopApplied;
            target.arrestPhysicsApplied =
                previous->arrestPhysicsApplied;
            target.arrestedAt = previous->arrestedAt;
            target.despawnRequested = previous->despawnRequested;
            target.nextArrestStopEnforcement =
                previous->nextArrestStopEnforcement;
        }
        const float speed =
            IVehicleView(target.vehicle).GetAbsoluteSpeed();
        if (!target.arrestedInFreeRoam &&
            std::isfinite(speed) &&
            speed >= m_config.m_fSpeedLimit) {
            target.speedingSince =
                sameFreeRoamTarget &&
                        previous->speedingSince != 0
                    ? previous->speedingSince
                    : now;
            target.violationLastSeen = now;
            target.actionableViolation =
                target.stableRefreshCount >=
                    kStableFreeRoamTargetRefreshes &&
                static_cast<DWORD>(
                    now - target.speedingSince) >=
                    m_config.m_dwDetectionConfirmation;
        }
        target.raceIndex = refreshedCount;
        const IVehicleAIView ai = vehicle.GetAIVehiclePtr();
        target.vehicleAi = ai.GetNativeObject();
        target.pursuit =
            ai.GetPursuit().GetNativeObject();
        const Vector3* position =
            vehicle.GetPosition();
        if (playerPosition && position) {
            target.distanceToPlayerSquared =
                DistanceSquared(*playerPosition, *position);
        }
        ++refreshedCount;
    }

    for (int i = 0; i < kMaxRaceEntries; ++i) {
        m_pursuit.GetTargets()[i] =
            i < refreshedCount
                ? refreshed[i]
                : PursuitTargetContext{};
    }
    m_pursuit.TargetCount() = refreshedCount;
    const auto* focused =
        FindPursuitTarget(m_pursuit.FocusTarget());
    if (!focused || focused->arrestedInFreeRoam) {
        m_pursuit.FocusTarget() = nullptr;
    }
}

void PoliceRuntime::SynchronizeRacerHeat() {
    const GRaceStatusView race =
        GRaceStatusView::Get();
    const bool raceContext =
        race.IsRacing();
    const auto update =
        m_racerHeat.Synchronize(
            m_pursuit.GetTargets(),
            m_pursuit.TargetCount(),
            raceContext,
            raceContext
                ? race.GetMaximumHeatLevel()
                : 0.0f);
    if (update.m_nAssigned > 0 || update.m_nRangesUpdated > 0)
    {
        static constexpr std::size_t kLineCapacity = 224;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "AI racer Heat synchronized: "
            "assigned=%ld rangesUpdated=%ld unchanged=%ld unavailable=%ld "
            "failed=%ld context=%s",
            update.m_nAssigned,
            update.m_nRangesUpdated,
            update.m_nUnchanged,
            update.m_nUnavailable,
            update.m_nFailed,
            raceContext ? "race" : "freeroam");
        DebugWrite(line);
    }
}

bool PoliceRuntime::IsPoliceVehicle(void* vehicle, void* ai) {
    return ai &&
        (IVehicleAIView(ai).IsPoliceUnit() ||
         IVehicleView::IsPoliceName(IVehicleView(vehicle).GetVehicleName()));
}

PursuitTargetContext* PoliceRuntime::SelectBalancedTarget(
        void* copVehicle,
        bool actionableViolationOnly) {
    const Vector3* copPosition = IVehicleView(copVehicle).GetPosition();
    PursuitTargetContext* best = nullptr;
    float bestDistance = std::numeric_limits<float>::max();
    const float maximumDistanceSquared =
        m_config.m_fDetectionRange *
        m_config.m_fDetectionRange;
    for (int i = 0; i < m_pursuit.TargetCount(); ++i) {
        auto& target = m_pursuit.GetTargets()[i];
        if (target.arrestedInFreeRoam ||
            !IsCurrentWorldTarget(target)) {
            continue;
        }
        const bool hasOwnPursuit = IPursuitView(target.pursuit).IsValid() &&
            nfs::AITargetView(IPursuitView(target.pursuit).GetTarget().GetNativeObject()).GetSimable() ==
                target.simable;
        const auto status = hasOwnPursuit
            ? IPursuitView(target.pursuit).GetPursuitStatus() : PursuitStatus::Unknown;
        if (hasOwnPursuit &&
            cpa::nfs::IsCompletedPursuit(
                status,
                IPursuitView(target.pursuit).IsPerpBusted())) {
            continue;
        }
        const bool joiningActivePursuit = hasOwnPursuit &&
            (status == PursuitStatus::InitialChase ||
             status == PursuitStatus::BackupRequested);
        // The two-car limit governs starting enforcement, not joining
        // an existing chase. An actively pursued racer need not commit
        // another speeding violation in front of each passing patrol.
        if (actionableViolationOnly && !joiningActivePursuit &&
            ((target.source == EPursuitTargetSource::FreeRoam &&
              !target.actionableViolation) ||
             target.assignedCops >= kMaximumAutomaticallyAssignedCopsPerTarget)) {
            continue;
        }
        const Vector3* targetPosition = IVehicleView(target.vehicle).GetPosition();
        const float distance =
            copPosition && targetPosition
                ? DistanceSquared(*copPosition, *targetPosition)
                : target.distanceToPlayerSquared;
        if (actionableViolationOnly &&
            distance > maximumDistanceSquared) {
            continue;
        }
        if (!best ||
            target.assignedCops < best->assignedCops ||
            (target.assignedCops == best->assignedCops &&
             distance < bestDistance)) {
            best = &target;
            bestDistance = distance;
        }
    }
    return best;
}

void PoliceRuntime::AssignCopGoal(void* ai, PursuitTargetContext* target) {
    if (!ai || !target || !m_hooks.m_pSetCopGoal ||
        !IsCurrentWorldTarget(*target)) return;
    ++target->assignedCops;
    auto* goal = static_cast<std::uint8_t*>(ai) +
        game::layout::AiCopPursuitInterfaceDelta;
    m_hooks.m_pSetCopGoal(goal, nullptr, target->simable);
}

void PoliceRuntime::RefreshNativePursuitState() {
    for (int i = 0; i < m_pursuit.TargetCount(); ++i) {
        auto& target = m_pursuit.GetTargets()[i];
        if (!target.pursuit) continue;
        // Preserve the last live level before native arrest cleanup changes Heat.
        if (!cpa::nfs::IsCompletedPursuit(IPursuitView(target.pursuit).GetPursuitStatus(),
                IPursuitView(target.pursuit).IsPerpBusted())) {
            const float heat = cpa::nfs::IPerpetratorView::Find(IVehicleView(target.vehicle)).GetHeat();
            if (std::isfinite(heat) && heat >= 1.0f) target.lastPursuitHeat = heat;
        }
        const int nativeCopCount =
            IPursuitView(target.pursuit).GetNumCops();
        target.nativeCopCount =
            nativeCopCount >= 0 &&
                    nativeCopCount <= kMaxActiveVehicleComponents
                ? nativeCopCount
                : 0;
        const float cooldownSeconds =
            IPursuitView(target.pursuit).GetCoolDownTimeRemaining();
        target.cooldownSecondsRemaining =
            std::isfinite(cooldownSeconds) &&
                    cooldownSeconds >= 0.0f
                ? cooldownSeconds
                : 0.0f;
        const float elapsedSeconds =
            IPursuitView(target.pursuit).GetPursuitDuration();
        target.pursuitElapsedSeconds =
            std::isfinite(elapsedSeconds) &&
                    elapsedSeconds >= 0.0f
                ? elapsedSeconds
                : 0.0f;
        const float arrestProgress =
            IPursuitView(target.pursuit).GetArrestProgress();
        target.arrestProgress =
            std::isfinite(arrestProgress) &&
                    arrestProgress >= 0.0f
                ? arrestProgress
                : 0.0f;
        target.inSight =
            IPursuitView(target.pursuit).IsPerpInSight();
        target.canShowBusted =
            IPursuitView(target.pursuit).PursuitMeterCanShowBusted();
    }
}

void PoliceRuntime::RepairCopTargets(void* playerSimable) {
    for (int i = 0; i < m_pursuit.TargetCount(); ++i) {
        m_pursuit.GetTargets()[i].assignedCops = 0;
    }

    int componentCount = 0;
    auto** components = ActiveVehicleComponents(&componentCount);
    if (!components) return;

    // Count valid native assignments first. This makes new/incorrect cops
    // choose the least-covered racer instead of all selecting racer zero.
    for (int i = 0; i < componentCount; ++i) {
        auto* component = components[i];
        if (!IsReadable(
                component,
                game::ActiveVehicleAudioComponent::MinimumReadableSize)) {
            continue;
        }
        auto* body = component->Vehicle();
        if (!IsReadable(body, game::PhysicsVehicle::MinimumReadableSize)) {
            continue;
        }
        void* simable = body->Simable();
        void* vehicle = IVehicleView::Find(ISimableView(simable)).GetNativeObject();
        void* ai = vehicle ? IVehicleView(vehicle).GetAIVehiclePtr().GetNativeObject() : nullptr;
        if (simable == playerSimable ||
            !IsPoliceVehicle(vehicle, ai)) continue;
        void* assignedSimable = nfs::AITargetView(IVehicleAIView(ai).GetTarget().GetNativeObject()).GetSimable();
        auto* assigned = FindPursuitTarget(assignedSimable);
        if (assigned) ++assigned->assignedCops;
    }

    int policeCount = 0;
    for (int i = 0; i < componentCount; ++i) {
        auto* component = components[i];
        if (!IsReadable(
                component,
                game::ActiveVehicleAudioComponent::MinimumReadableSize)) {
            continue;
        }
        auto* body = component->Vehicle();
        if (!IsReadable(body, game::PhysicsVehicle::MinimumReadableSize)) {
            continue;
        }
        void* simable = body->Simable();
        void* vehicle = IVehicleView::Find(ISimableView(simable)).GetNativeObject();
        void* ai = vehicle ? IVehicleView(vehicle).GetAIVehiclePtr().GetNativeObject() : nullptr;
        if (simable == playerSimable ||
            !IsPoliceVehicle(vehicle, ai)) continue;
        ++policeCount;

        void* personalTarget = IVehicleAIView(ai).GetTarget().GetNativeObject();
        void* assignedSimable = nfs::AITargetView(personalTarget).GetSimable();
        if (!assignedSimable) {
            // Join a nearby active chase, or start enforcement for a
            // confirmed violation. Ordinary traffic never activates a patrol.
            auto* offender =
                SelectBalancedTarget(vehicle, true);
            if (offender) {
                AssignCopGoal(ai, offender);
            }
            continue;
        }
        const auto* assignedTarget =
            FindPursuitTarget(assignedSimable);
        if (assignedTarget &&
            !assignedTarget->arrestedInFreeRoam) {
            continue;
        }
        if (!assignedTarget &&
            assignedSimable != playerSimable &&
            IsUsableRacer(assignedSimable)) {
            continue;
        }

        auto* replacement = SelectBalancedTarget(vehicle);
        if (replacement) {
            AssignCopGoal(ai, replacement);
        } else {
            Clear(personalTarget);
        }
    }

    if (m_config.m_bDebugLog &&
        (policeCount != m_pursuit.GetDiagnostics().m_nLastCopCount ||
         m_pursuit.TargetCount() != m_pursuit.GetDiagnostics().m_nLastTargetCount)) {
        static constexpr std::size_t kLineCapacity = 160;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "pursuit registry: racers=%ld police=%ld",
            m_pursuit.TargetCount(), policeCount);
        DebugWrite(line);
        m_pursuit.GetDiagnostics().m_nLastCopCount = policeCount;
        m_pursuit.GetDiagnostics().m_nLastTargetCount = m_pursuit.TargetCount();
    }
    RefreshNativePursuitState();
}

void PoliceRuntime::RetargetAllCops(
        void* playerVehicle, void* playerSimable, void* racer) {
    (void)playerVehicle;
    void* pursuit =
        IPursuitView(m_pursuit.NativePursuit()).IsValid()
            ? m_pursuit.NativePursuit()
            : nullptr;
    void* globalTarget = pursuit ? IPursuitView(pursuit).GetTarget().GetNativeObject() : nullptr;
    if (racer) {
        Acquire(globalTarget, racer);
    } else if (nfs::AITargetView(globalTarget).GetSimable() == playerSimable) {
        Clear(globalTarget);
    }
    RepairCopTargets(playerSimable);
}

}  // namespace cpa::runtime
