#include "pursuit/targeting_component.hpp"

#include "audio/audio_component.hpp"
#include "audio/constants/audio_constants.hpp"
#include "core/constants/platform_constants.hpp"
#include "core/game_memory.hpp"
#include "core/vector3.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/hud_component.hpp"
#include "nfs/cop_manager.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/perpetrator.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/race_status.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/constants/pursuit_constants.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/pursuit_component.hpp"
#include "pursuit/types/pursuit_target.hpp"
#include "race/constants/race_constants.hpp"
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
using cpa::nfs::PursuitStatus;
using cpa::nfs::IPursuitView;
using cpa::nfs::CAICopManager;
using cpa::nfs::IVehicleAIView;
using cpa::nfs::GRaceStatusView;
using cpa::nfs::ISimableView;
using cpa::nfs::IVehicleView;

using namespace cpa::hooks;

void TargetingComponent::ObservePoliceRacePursuitContinuation() {
    if (!m_raceComponent.PoliceArrestRaceActive() ||
        (!m_pursuitComponent.Pursuit().GetSession().IsActive() &&
         !m_pursuitComponent.Pursuit().GetSession().IsJoining())) {
        return;
    }

    void* targetSimable =
        m_pursuitComponent.Pursuit().GetSession().IsActive()
            ? m_pursuitComponent.Pursuit().GetSession().activeTarget
            : m_pursuitComponent.Pursuit().GetSession().candidateTarget;
    if (!cpa::GameMemory::IsReadable(targetSimable)) {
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
    m_pursuitComponent.PursuitContinuation().Observe(
        targetSimable,
        vehicle.GetVehicleName(),
        target ? target->raceIndex : -1,
        position ? &position->x : nullptr,
        m_pursuitComponent.Player().GetPursuitAI().canSeeTarget,
        m_pursuitComponent.Player().GetPursuitAI().
            withinEngagementRadius);
}

bool TargetingComponent::SuspendPoliceRacePursuit(
        EPolicePursuitTransitionReason reason,
        DWORD now) {
    ObservePoliceRacePursuitContinuation();
    if (!m_pursuitComponent.PursuitContinuation().Suspend(
            reason,
            m_pursuitComponent.Lifecycle().GetWorldGeneration(),
            now)) {
        return false;
    }

    m_log(
        reason ==
                EPolicePursuitTransitionReason::
                    RaceCompleted
            ? "police pursuit suspended across race results"
            : "police pursuit suspended across race exit");
    return true;
}

    TargetingComponent::ResolveContinuedPursuitTarget() {
    if (!m_pursuitComponent.PursuitContinuation().IsResolving()) {
        return nullptr;
    }

    const auto& snapshot =
        m_pursuitComponent.PursuitContinuation().GetSnapshot();
    PursuitTargetContext* best = nullptr;
    float bestDistanceSquared =
        std::numeric_limits<float>::max();
    const Vector3 previousPosition{
        snapshot.m_fPositionX,
        snapshot.m_fPositionY,
        snapshot.m_fPositionZ};
    for (int index = 0;
         index < m_pursuitComponent.Pursuit().TargetCount();
         ++index) {
        auto& target =
            m_pursuitComponent.Pursuit().GetTargets()[index];
        if (!IsCurrentWorldTarget(target)) {
            continue;
        }
        const IVehicleView vehicle(target.vehicle);
        const Vector3* position =
            vehicle.GetPosition();
        if (!m_pursuitComponent.PursuitContinuation().Matches(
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

bool TargetingComponent::UpdateContinuedPursuit(
        void* playerVehicle,
        void* playerSimable,
        DWORD now) {
    const GRaceStatusView raceStatus =
        GRaceStatusView::Get();
    if (!raceStatus.IsFreeroam() ||
        !m_pursuitComponent.PursuitContinuation().IsPending()) {
        return false;
    }

    if (m_pursuitComponent.PursuitContinuation().IsSuspended()) {
        // A post-race frontend can replace the gameplay HUD without
        // exposing an intermediate loading tick. Treat the first driving
        // Free Roam tick as a new logical world even when PlayerCar kept
        // the same native address.
        if (!m_pursuitComponent.PursuitContinuation().BeginResolve(
                m_pursuitComponent.Lifecycle().GetWorldGeneration(),
                now)) {
            return true;
        }
        m_hudComponent.SetPolicePlayerMinimapClassification(true);
        m_log(
            "resolving suspended police pursuit in Free Roam");
    }

    if (m_pursuitComponent.PursuitContinuation().IsJoinPending()) {
        void* continuedTarget =
            m_pursuitComponent.PursuitContinuation().GetSnapshot().
                m_pResolvedSimable;
        if (m_pursuitComponent.Pursuit().GetSession().IsActive() &&
            m_pursuitComponent.PursuitContinuation().IsJoinedTarget(
                m_pursuitComponent.Pursuit().GetSession().activeTarget)) {
            m_pursuitComponent.PursuitContinuation().Complete();
            m_log(
                "police pursuit continued after race transition");
            return false;
        }
        if (m_pursuitComponent.Pursuit().GetSession().HasJoinFailed() ||
            m_pursuitComponent.Pursuit().NativeJoinFailed()) {
            if (static_cast<LONG>(
                    m_pursuitComponent.Pursuit().JoinFailureUntil() -
                    now) > 0) {
                return true;
            }
            m_pursuitComponent.Pursuit().GetSession().Reset();
            m_pursuitComponent.Pursuit().NativeJoinFailed() = false;
            m_pursuitComponent.Pursuit().JoinFailureUntil() = 0;
            m_pursuitComponent.PursuitContinuation().ReturnToResolve();
            m_log(
                "retrying continued police pursuit join");
        } else if (
            !m_pursuitComponent.Pursuit().GetSession().IsJoining() &&
            (!m_pursuitComponent.Pursuit().GetSession().IsActive() ||
             m_pursuitComponent.Pursuit().GetSession().activeTarget !=
                 continuedTarget)) {
            m_pursuitComponent.PursuitContinuation().ReturnToResolve();
        } else {
            return true;
        }
    }

    if (m_pursuitComponent.PursuitContinuation().HasResolveTimedOut(
            now,
            kPursuitContinuationResolveTimeoutMs)) {
        m_pursuitComponent.PursuitContinuation().Reset();
        m_log(
            "continued police pursuit cancelled: "
            "suspect did not enter Free Roam world");
        return false;
    }

    PursuitTargetContext* target =
        ResolveContinuedPursuitTarget();
    if (!target) {
        return true;
    }

    m_pursuitComponent.Pursuit().FocusTarget() = target->simable;
    m_pursuitComponent.Pursuit().GetDetection().
        m_pAcceptedOffender = nullptr;
    m_pursuitComponent.Pursuit().GetDetection().
        m_nAcceptedWorldGeneration = 0;
    if (!DispatchNativeCopToSpeedingRacer(
            playerVehicle,
            playerSimable,
            *target)) {
        return true;
    }
    m_pursuitComponent.PursuitContinuation().MarkJoinPending(
        target->simable);
    m_hudComponent.Hud().GetState().m_szStatusText[0] = '\0';
    m_log(
        "continued suspect dispatched to PlayerCar "
        "without a new manual request");
    return true;
}

bool TargetingComponent::IsSelectablePursuitTarget(
        const PursuitTargetContext& target,
        bool policeRace) {
    if (target.arrestedInFreeRoam ||
        !IsCurrentWorldTarget(target)) {
        return false;
    }

    if (policeRace) {
        if (m_raceComponent.IsResolvedRaceOpponent(target.simable)) {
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

PursuitTargetContext* TargetingComponent::SelectNextPursuitTarget(
        bool policeRace) {
    const int targetCount = m_pursuitComponent.Pursuit().TargetCount();
    if (targetCount < kMinimumTargetsForSwitch) {
        return nullptr;
    }

    void* anchor =
        m_pursuitComponent.Pursuit().GetTargetSelector().HasRequest()
            ? m_pursuitComponent.Pursuit().GetTargetSelector().
                  GetRequestedTarget()
            : m_pursuitComponent.Pursuit().GetSession().activeTarget;
    int anchorIndex = -1;
    for (int i = 0; i < targetCount; ++i) {
        if (m_pursuitComponent.Pursuit().GetTargets()[i].simable == anchor) {
            anchorIndex = i;
            break;
        }
    }

    for (int offset = 1; offset <= targetCount; ++offset) {
        const int index =
            (anchorIndex + offset + targetCount) %
            targetCount;
        auto& target = m_pursuitComponent.Pursuit().GetTargets()[index];
        if (target.simable !=
                m_pursuitComponent.Pursuit().GetSession().activeTarget &&
            IsSelectablePursuitTarget(
                target, policeRace)) {
            return &target;
        }
    }
    return nullptr;
}

void TargetingComponent::RestorePreviousPursuitTarget(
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
        m_log(
            "police-player target switch rollback "
            "could not restore previous pursuit");
        return;
    }

    m_pursuitComponent.Pursuit().FocusTarget() = previousTarget;
    m_log(
        "police-player target switch rolled back "
        "to previous pursuit");
}

void TargetingComponent::UpdatePursuitTargetSelection(
        void* playerVehicle,
        void* playerSimable,
        bool policeRace,
        DWORD now) {
    auto& selector =
        m_pursuitComponent.Pursuit().GetTargetSelector();
    const bool keyDown =
        m_config.m_nNextTargetKey > 0 &&
        (GetAsyncKeyState(
             m_config.m_nNextTargetKey) &
         cpa::platform::KeyDownMask) != 0;
    const bool keyPressed =
        selector.ObserveNextKey(keyDown);

    if (m_audioComponent.IsGameAudioPaused()) {
        return;
    }

    if (keyPressed && !selector.HasRequest()) {
        if (!m_pursuitComponent.Pursuit().GetSession().IsActive() ||
            !m_pursuitComponent.PlayerPursuitPresentationActive()) {
            m_log(
                "target switch ignored outside an "
                "active police pursuit");
        } else if (
            auto* nextTarget =
                SelectNextPursuitTarget(
                    policeRace)) {
            void* previousTarget =
                m_pursuitComponent.Pursuit().GetSession().activeTarget;
            if (selector.RequestSwitch(
                    previousTarget,
                    nextTarget->simable,
                    now)) {
                m_audioComponent.State().m_dwSuppressLostVisualUntil =
                    now + kLostVisualHandoffSuppressionMs;
                static constexpr std::size_t kLineCapacity = 192;
                char line[kLineCapacity]{};
                wsprintfA(
                    line,
                    "police-player target switch requested: "
                    "previous=%p next=%p",
                    previousTarget,
                    nextTarget->simable);
                m_log(line);
            }
        } else {
            m_log(
                "target switch ignored: no other "
                "eligible pursued racer");
        }
    }

    if (!selector.HasRequest()) {
        return;
    }
    if (!m_pursuitComponent.Pursuit().GetSession().IsActive()) {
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
        m_log(
            "police-player target switch request timed out");
        return;
    }

    auto* requested = FindPursuitTarget(
        selector.GetRequestedTarget());
    if (!requested ||
        !IsSelectablePursuitTarget(
            *requested, policeRace)) {
        selector.CancelSwitch();
        m_log(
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
    if (!m_pursuitComponent.PreparePolicePlayerRequest(
            playerVehicle, playerSimable)) {
        selector.CancelSwitch();
        return;
    }

    void* previousTarget =
        selector.GetPreviousTarget();
    void* previousPursuit =
        m_pursuitComponent.Pursuit().NativePursuit();
    m_pursuitComponent.Pursuit().GetRadio().BeginTargetSwitch(
        previousPursuit, now);
    m_pursuitComponent.Pursuit().GetBullhorn().Clear();
    m_pursuitComponent.Pursuit().GetDiagnostics().
        m_pRadioPromotedPursuit = nullptr;
    m_pursuitComponent.Pursuit().GetDiagnostics().
        m_pRadioPromotionFailure = nullptr;
    m_pursuitComponent.Pursuit().GetDiagnostics().
        m_pBullhornFailure = nullptr;
    m_pursuitComponent.ResetBustedAiStopState();
    m_pursuitComponent.DetachPlayerFromPursuit(true);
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
            &m_pursuitComponent.Pursuit().PendingVehicle(), nullptr);
        m_pursuitComponent.DetachPlayerFromPursuit();
        selector.CancelSwitch();
        RestorePreviousPursuitTarget(
            playerVehicle,
            playerSimable,
            previousTarget,
            policeRace);
        m_log(
            "police-player target switch dispatch failed");
        return;
    }

    m_hudComponent.Hud().GetState().m_szStatusText[0] = '\0';
    m_log(
        "police-player detached from previous pursuit "
        "and dispatched to selected target");
}

void TargetingComponent::RefreshPursuitTargets(
        void* playerVehicle, void* playerSimable) {
    PursuitTargetContext refreshed[kMaxRaceEntries]{};
    int refreshedCount = 0;
    const std::uint32_t worldGeneration =
        m_pursuitComponent.Lifecycle().GetWorldGeneration();
    const GRaceStatusView race = GRaceStatusView::Get();
    if (!race.IsValid()) {
        m_pursuitComponent.Pursuit().TargetCount() = 0;
        m_pursuitComponent.Pursuit().FocusTarget() = nullptr;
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
             !m_raceComponent.Race().IsArrestedOpponent(race.GetParameters(), simable)) ||
            m_raceComponent.Race().IsFinishedOpponent(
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
        m_pursuitComponent.Pursuit().GetTargets()[i] =
            i < refreshedCount
                ? refreshed[i]
                : PursuitTargetContext{};
    }
    m_pursuitComponent.Pursuit().TargetCount() = refreshedCount;

    if (!FindPursuitTarget(m_pursuitComponent.Pursuit().FocusTarget())) {
        if (m_pursuitComponent.Pursuit().FocusTarget()) {
            m_log(
                "focus racer left the pursuit; selecting another");
        }
        m_pursuitComponent.Pursuit().FocusTarget() = nullptr;
        float nearest = std::numeric_limits<float>::max();
        for (int i = 0; i < m_pursuitComponent.Pursuit().TargetCount(); ++i) {
            if (m_pursuitComponent.Pursuit().GetTargets()[i].distanceToPlayerSquared < nearest) {
                nearest =
                    m_pursuitComponent.Pursuit().GetTargets()[i].distanceToPlayerSquared;
                m_pursuitComponent.Pursuit().FocusTarget() = m_pursuitComponent.Pursuit().GetTargets()[i].simable;
            }
        }
        if (m_pursuitComponent.Pursuit().FocusTarget()) {
            m_log(
                "selected stable AI racer as HUD pursuit focus");
        }
    }
}

void* TargetingComponent::SelectStableRacer(void* playerVehicle) {
    if (FindPursuitTarget(m_pursuitComponent.Pursuit().FocusTarget())) return m_pursuitComponent.Pursuit().FocusTarget();
    RefreshPursuitTargets(playerVehicle, m_pursuitComponent.PlayerSimable());
    return m_pursuitComponent.Pursuit().FocusTarget();
}

game::ActiveVehicleAudioComponent** TargetingComponent::ActiveVehicleComponents(
        int* countOut) {
    if (countOut) *countOut = 0;
    auto* listSlot = reinterpret_cast<std::uintptr_t*>(
        cpa::GameMemory::Rebase(
            game::address::global::ActiveVehicleAudioComponents));
    auto* countSlot = reinterpret_cast<int*>(
        cpa::GameMemory::Rebase(
            game::address::global::ActiveVehicleAudioComponentCount));
    if (!cpa::GameMemory::IsReadable(listSlot) || !cpa::GameMemory::IsReadable(countSlot)) return nullptr;
    const int count = *countSlot;
    auto** components =
        reinterpret_cast<game::ActiveVehicleAudioComponent**>(*listSlot);
    if (!components || count <= 0 ||
        count > kMaxActiveVehicleComponents ||
        !cpa::GameMemory::IsReadable(
            components,
            static_cast<std::size_t>(count) * sizeof(void*))) {
        return nullptr;
    }
    if (countOut) *countOut = count;
    return components;
}

bool TargetingComponent::IsTargetPresentInCurrentComponents(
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
        if (!cpa::GameMemory::IsReadable(
                component,
                game::ActiveVehicleAudioComponent::
                    MinimumReadableSize)) {
            continue;
        }
        auto* body = component->Vehicle();
        if (!cpa::GameMemory::IsReadable(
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

bool TargetingComponent::IsCurrentWorldTarget(
        const PursuitTargetContext& target,
        bool requireStable) {
    if (target.worldGeneration == 0 ||
        target.worldGeneration !=
            m_pursuitComponent.Lifecycle().GetWorldGeneration() ||
        target.source == EPursuitTargetSource::Unknown ||
        (requireStable &&
         target.source == EPursuitTargetSource::FreeRoam &&
         target.stableRefreshCount <
             kStableFreeRoamTargetRefreshes)) {
        return false;
    }
    return IsTargetPresentInCurrentComponents(target);
}

const PursuitTargetContext* TargetingComponent::PreviousTarget(
        void* simable, void* vehicle,
        std::uint32_t worldGeneration) {
    auto* previous = FindPursuitTarget(simable);
    return previous && previous->vehicle == vehicle &&
            previous->worldGeneration == worldGeneration
        ? previous
        : nullptr;
}

bool TargetingComponent::VehicleCanBePursued(void* vehicle) {
    return IVehicleView(vehicle).FindInterface(
               game::address::function::
                   GetPerpetratorInterfaceHandle) != nullptr;
}

void TargetingComponent::RefreshFreeRoamTargets(
        void* playerVehicle, void* playerSimable) {
    PursuitTargetContext refreshed[kMaxRaceEntries]{};
    int refreshedCount = 0;
    const DWORD now = GetTickCount();
    const std::uint32_t worldGeneration =
        m_pursuitComponent.Lifecycle().GetWorldGeneration();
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
        if (!cpa::GameMemory::IsReadable(
                component,
                game::ActiveVehicleAudioComponent::
                    MinimumReadableSize)) {
            continue;
        }
        auto* body = component->Vehicle();
        if (!cpa::GameMemory::IsReadable(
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
        m_pursuitComponent.Pursuit().GetTargets()[i] =
            i < refreshedCount
                ? refreshed[i]
                : PursuitTargetContext{};
    }
    m_pursuitComponent.Pursuit().TargetCount() = refreshedCount;
    const auto* focused =
        FindPursuitTarget(m_pursuitComponent.Pursuit().FocusTarget());
    if (!focused || focused->arrestedInFreeRoam) {
        m_pursuitComponent.Pursuit().FocusTarget() = nullptr;
    }
}

void TargetingComponent::SynchronizeRacerHeat() {
    const GRaceStatusView race =
        GRaceStatusView::Get();
    const bool raceContext =
        race.IsRacing();
    const auto update =
        m_racerHeat.Synchronize(
            m_pursuitComponent.Pursuit().GetTargets(),
            m_pursuitComponent.Pursuit().TargetCount(),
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
        m_log(line);
    }
}

bool TargetingComponent::IsPoliceVehicle(void* vehicle, void* ai) {
    return ai &&
        (IVehicleAIView(ai).IsPoliceUnit() ||
         IVehicleView::IsPoliceName(IVehicleView(vehicle).GetVehicleName()));
}

PursuitTargetContext* TargetingComponent::SelectBalancedTarget(
        void* copVehicle,
        bool actionableViolationOnly) {
    const Vector3* copPosition = IVehicleView(copVehicle).GetPosition();
    PursuitTargetContext* best = nullptr;
    float bestDistance = std::numeric_limits<float>::max();
    const float maximumDistanceSquared =
        m_config.m_fDetectionRange *
        m_config.m_fDetectionRange;
    for (int i = 0; i < m_pursuitComponent.Pursuit().TargetCount(); ++i) {
        auto& target = m_pursuitComponent.Pursuit().GetTargets()[i];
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

void TargetingComponent::AssignCopGoal(void* ai, PursuitTargetContext* target) {
    if (!ai || !target || !m_hooks.m_pSetCopGoal ||
        !IsCurrentWorldTarget(*target)) return;
    ++target->assignedCops;
    auto* goal = static_cast<std::uint8_t*>(ai) +
        game::layout::AiCopPursuitInterfaceDelta;
    m_hooks.m_pSetCopGoal(goal, nullptr, target->simable);
}

void TargetingComponent::RefreshNativePursuitState() {
    for (int i = 0; i < m_pursuitComponent.Pursuit().TargetCount(); ++i) {
        auto& target = m_pursuitComponent.Pursuit().GetTargets()[i];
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

void TargetingComponent::RepairCopTargets(void* playerSimable) {
    for (int i = 0; i < m_pursuitComponent.Pursuit().TargetCount(); ++i) {
        m_pursuitComponent.Pursuit().GetTargets()[i].assignedCops = 0;
    }

    int componentCount = 0;
    auto** components = ActiveVehicleComponents(&componentCount);
    if (!components) return;

    // Count valid native assignments first. This makes new/incorrect cops
    // choose the least-covered racer instead of all selecting racer zero.
    for (int i = 0; i < componentCount; ++i) {
        auto* component = components[i];
        if (!cpa::GameMemory::IsReadable(
                component,
                game::ActiveVehicleAudioComponent::MinimumReadableSize)) {
            continue;
        }
        auto* body = component->Vehicle();
        if (!cpa::GameMemory::IsReadable(body, game::PhysicsVehicle::MinimumReadableSize)) {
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
        if (!cpa::GameMemory::IsReadable(
                component,
                game::ActiveVehicleAudioComponent::MinimumReadableSize)) {
            continue;
        }
        auto* body = component->Vehicle();
        if (!cpa::GameMemory::IsReadable(body, game::PhysicsVehicle::MinimumReadableSize)) {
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
            m_pursuitComponent.Clear(personalTarget);
        }
    }

    if (m_config.m_bDebugLog &&
        (policeCount != m_pursuitComponent.Pursuit().GetDiagnostics().m_nLastCopCount ||
         m_pursuitComponent.Pursuit().TargetCount() != m_pursuitComponent.Pursuit().GetDiagnostics().m_nLastTargetCount)) {
        static constexpr std::size_t kLineCapacity = 160;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "pursuit registry: racers=%ld police=%ld",
            m_pursuitComponent.Pursuit().TargetCount(), policeCount);
        m_log(line);
        m_pursuitComponent.Pursuit().GetDiagnostics().m_nLastCopCount = policeCount;
        m_pursuitComponent.Pursuit().GetDiagnostics().m_nLastTargetCount = m_pursuitComponent.Pursuit().TargetCount();
    }
    RefreshNativePursuitState();
}

void TargetingComponent::RetargetAllCops(
        void* playerVehicle, void* playerSimable, void* racer) {
    (void)playerVehicle;
    void* pursuit =
        IPursuitView(m_pursuitComponent.Pursuit().NativePursuit()).IsValid()
            ? m_pursuitComponent.Pursuit().NativePursuit()
            : nullptr;
    void* globalTarget = pursuit ? IPursuitView(pursuit).GetTarget().GetNativeObject() : nullptr;
    if (racer) {
        m_pursuitComponent.Acquire(globalTarget, racer);
    } else if (nfs::AITargetView(globalTarget).GetSimable() == playerSimable) {
        m_pursuitComponent.Clear(globalTarget);
    }
    RepairCopTargets(playerSimable);
}

}  // namespace cpa::runtime
