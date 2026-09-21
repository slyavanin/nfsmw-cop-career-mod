#include "pursuit/targeting_component.hpp"
#include "game/game.hpp"
#include "platform/mw05/types.hpp"

#include "audio/sound_system.hpp"
#include "audio/audio_constants.hpp"
#include "platform/platform_constants.hpp"
#include "platform/game_memory.hpp"
#include "core/vector3.hpp"
#include "game/game_hooks.hpp"
#include "game/police_hook_state.hpp"
#include "hud/hud_system.hpp"
#include "pursuit/cop_manager.hpp"
#include "platform/mw05/native.hpp"
#include "pursuit/perpetrator.hpp"
#include "pursuit/pursuit.hpp"
#include "race/race_status.hpp"
#include "vehicle/vehicle.hpp"
#include "audio/vehicle_audio.hpp"
#include "pursuit/pursuit_constants.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/pursuit_system.hpp"
#include "pursuit/pursuit_target.hpp"
#include "race/race_constants.hpp"
#include "race/race_system.hpp"
#include "game/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <limits>

namespace cpa::runtime
{
using PursuitTargetContext = PursuitTarget;
using nfs::CAICopManager;
using nfs::GRaceStatusView;
using nfs::IPursuitView;
using nfs::ISimableView;
using nfs::IVehicleAIView;
using nfs::IVehicleView;
using nfs::PursuitStatus;

using namespace cpa::hooks;

namespace
{
void RefreshTargetVehicleContext(PursuitTarget& target, const IVehicleView& vehicle, const Vector3* playerPosition)
{
    const auto ai = vehicle.GetAIVehiclePtr();
    target.vehicleAi = ai.GetNativeObject();
    target.pursuit = ai.GetPursuit().GetNativeObject();
    const auto* position = vehicle.GetPosition();
    if (playerPosition && position)
    {
        target.distanceToPlayerSquared = DistanceSquared(*playerPosition, *position);
    }
}
} // namespace

void TargetingComponent::ObservePoliceRacePursuitContinuation()
{
    if (!g_pGame->pRace->PoliceArrestRaceActive() || (
            !g_pGame->pPlayer->Session().IsActive() && !g_pGame->pPlayer->Session().IsJoining()))
    {
        return;
    }

    native::ISimable* targetSimable = g_pGame->pPlayer->Session().IsActive()
                                          ? g_pGame->pPlayer->Session().activeTarget
                                          : g_pGame->pPlayer->Session().candidateTarget;
    if (!g_pGame->pPlatform->pMemory->IsReadable(targetSimable))
    {
        return;
    }
    const IVehicleView vehicle = g_pGame->pVehicles->GetSimable(targetSimable).GetVehicle();
    if (!vehicle.IsValid())
    {
        return;
    }
    const PursuitTargetContext* target = FindPursuitTarget(targetSimable);
    const Vector3* position = vehicle.GetPosition();
    g_pGame->pPursuit->PursuitContinuation().Observe(
        targetSimable,
        vehicle.GetVehicleName(),
        target ? target->raceIndex : -1,
        position ? &position->x : nullptr,
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().canSeeTarget,
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().withinEngagementRadius
    );
}

bool TargetingComponent::SuspendPoliceRacePursuit(EPolicePursuitTransitionReason reason, DWORD now)
{
    ObservePoliceRacePursuitContinuation();
    if (!g_pGame->pPursuit->PursuitContinuation().Suspend(reason, g_pGame->pWorld->GetGeneration(), now))
    {
        return false;
    }

    g_pGame->pPlatform->LogMessage(
        reason == EPolicePursuitTransitionReason::RaceCompleted
            ? "police pursuit suspended across race results"
            : "police pursuit suspended across race exit"
    );
    return true;
}

bool TargetingComponent::UpdateContinuedPursuit(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    DWORD now
)
{
    const GRaceStatusView raceStatus = g_pGame->pRace->GetStatus();
    if (!g_pGame->pWorld->IsAvailable() || !raceStatus.IsFreeroam() || !g_pGame->pPursuit->PursuitContinuation().
        IsPending())
    {
        return false;
    }

    if (g_pGame->pPursuit->PursuitContinuation().IsSuspended())
    {
        // A post-race frontend can replace the gameplay HUD without
        // exposing an intermediate loading tick. Resume once Free Roam is
        // driving again, without manufacturing a new world generation.
        if (!g_pGame->pPursuit->PursuitContinuation().BeginResolve(g_pGame->pWorld->GetGeneration(), now, true))
        {
            return true;
        }
        g_pGame->pHUD->SetPolicePlayerMinimapClassification(true);
        g_pGame->pPlatform->LogMessage("resolving suspended police pursuit in Free Roam");
    }

    if (g_pGame->pPursuit->PursuitContinuation().IsJoinPending())
    {
        void* continuedTarget = g_pGame->pPursuit->PursuitContinuation().GetSnapshot().m_pResolvedSimable;
        if (g_pGame->pPlayer->Session().IsActive() && g_pGame->pPursuit->PursuitContinuation().IsJoinedTarget(
                g_pGame->pPlayer->Session().activeTarget
            ))
        {
            g_pGame->pPursuit->PursuitContinuation().Complete();
            g_pGame->pPlatform->LogMessage("police pursuit continued after race transition");
            return false;
        }
        if (g_pGame->pPlayer->Session().HasJoinFailed() || g_pGame->pPursuit->Pursuit().NativeJoinFailed())
        {
            if (static_cast<LONG>(g_pGame->pPursuit->Pursuit().JoinFailureUntil() - now) > 0)
            {
                return true;
            }
            g_pGame->pPlayer->Session().Reset();
            g_pGame->pPursuit->Pursuit().NativeJoinFailed() = false;
            g_pGame->pPursuit->Pursuit().JoinFailureUntil() = 0;
            g_pGame->pPursuit->PursuitContinuation().ReturnToResolve();
            g_pGame->pPlatform->LogMessage("retrying continued police pursuit join");
        }
        else if (!g_pGame->pPlayer->Session().IsJoining() && (
                     !g_pGame->pPlayer->Session().IsActive() || g_pGame->pPlayer->Session().activeTarget !=
                     continuedTarget))
        {
            g_pGame->pPursuit->PursuitContinuation().ReturnToResolve();
        }
        else
        {
            return true;
        }
    }

    if (g_pGame->pPursuit->PursuitContinuation().HasResolveTimedOut(now, kPursuitContinuationResolveTimeoutMs))
    {
        g_pGame->pPursuit->PursuitContinuation().Reset();
        g_pGame->pPlatform->LogMessage("continued police pursuit cancelled: " "suspect did not enter Free Roam world");
        return false;
    }

    PursuitTargetContext* target = ResolveContinuedPursuitTarget();
    if (!target)
    {
        return true;
    }

    g_pGame->pPursuit->Pursuit().FocusTarget() = target->simable;
    g_pGame->pPursuit->Pursuit().GetDetection().m_pAcceptedOffender = nullptr;
    g_pGame->pPursuit->Pursuit().GetDetection().m_nAcceptedWorldGeneration = 0;
    if (!DispatchNativeCopToSpeedingRacer(playerVehicle, playerSimable, *target))
    {
        return true;
    }
    g_pGame->pPursuit->PursuitContinuation().MarkJoinPending(target->simable);
    g_pGame->pHUD->Hud().GetState().m_szStatusText[0] = '\0';
    g_pGame->pPlatform->LogMessage("continued suspect dispatched to PlayerCar " "without a new manual request");
    return true;
}

bool TargetingComponent::IsSelectablePursuitTarget(const PursuitTargetContext& target, bool policeRace)
{
    if (target.arrestedInFreeRoam || !IsCurrentWorldTarget(target))
    {
        return false;
    }

    if (policeRace)
    {
        if (g_pGame->pRace->IsResolvedRaceOpponent(target.simable))
        {
            return false;
        }
        if (!g_pGame->pAI->GetPursuit(target.pursuit).IsValid())
        {
            return true;
        }
        if (g_pGame->pAI->GetTarget(g_pGame->pAI->GetPursuit(target.pursuit).GetTarget().GetNativeObject()).GetSimable()
            != target.simable || cpa::nfs::IsCompletedPursuit(
                g_pGame->pAI->GetPursuit(target.pursuit).GetPursuitStatus(),
                g_pGame->pAI->GetPursuit(target.pursuit).IsPerpBusted()
            ))
        {
            return false;
        }

        // A live task can have zero cops after PlayerCar switches away.
        // Rejoin through AddVehicle rather than the manager's new-task slot.
        return true;
    }

    if (!g_pGame->pAI->GetPursuit(target.pursuit).IsValid() || g_pGame->pAI->GetTarget(
            g_pGame->pAI->GetPursuit(target.pursuit).GetTarget().GetNativeObject()
        ).GetSimable() != target.simable)
    {
        return false;
    }
    return !cpa::nfs::IsCompletedPursuit(
        g_pGame->pAI->GetPursuit(target.pursuit).GetPursuitStatus(),
        g_pGame->pAI->GetPursuit(target.pursuit).IsPerpBusted()
    );
}

void TargetingComponent::RestorePreviousPursuitTarget(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    native::ISimable* previousTarget,
    bool policeRace
)
{
    auto* previous = FindPursuitTarget(previousTarget);
    if (!previous || !IsSelectablePursuitTarget(*previous, policeRace) || !(ResolveExistingPursuitForTarget(*previous)
                                                                                ? JoinExistingPursuitTarget(
                                                                                    playerVehicle,
                                                                                    playerSimable,
                                                                                    *previous,
                                                                                    GetTickCount()
                                                                                )
                                                                                : DispatchNativeCopToSpeedingRacer(
                                                                                    playerVehicle,
                                                                                    playerSimable,
                                                                                    *previous
                                                                                )))
    {
        g_pGame->pPlatform->LogMessage("police-player target switch rollback " "could not restore previous pursuit");
        return;
    }

    g_pGame->pPursuit->Pursuit().FocusTarget() = previousTarget;
    g_pGame->pPlatform->LogMessage("police-player target switch rolled back " "to previous pursuit");
}

void TargetingComponent::UpdatePursuitTargetSelection(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    bool policeRace,
    DWORD now
)
{
    auto& selector = g_pGame->pPursuit->Pursuit().GetTargetSelector();
    const bool keyDown = g_pGame->pPlatform->Configuration().m_nNextTargetKey > 0 && (GetAsyncKeyState(
                             g_pGame->pPlatform->Configuration().m_nNextTargetKey
                         ) & platform::KeyDownMask) != 0;
    const bool keyPressed = selector.ObserveNextKey(keyDown);

    if (g_pGame->pSound->IsGameAudioPaused())
    {
        return;
    }

    if (keyPressed && !selector.HasRequest())
    {
        if (policeRace && !g_pGame->pPlayer->Session().IsActive() && !g_pGame->pPlayer->Session().IsJoining() && !
            g_pGame->pPlayer->Session().HasJoinFailed())
        {
            if (auto* nextTarget = SelectNextPursuitTarget(true))
            {
                g_pGame->pPursuit->Pursuit().FocusTarget() = nextTarget->simable;
                g_pGame->pHUD->Hud().GetState().m_szStatusText[0] = '\0';
                g_pGame->pPlatform->LogMessage("next race pursuit candidate selected; waiting for H");
            }
        }
        else if (!g_pGame->pPlayer->Session().IsActive() || !g_pGame->pPursuit->PlayerPursuitPresentationActive())
        {
            g_pGame->pPlatform->LogMessage("target switch ignored outside an " "active police pursuit");
        }
        else if (auto* nextTarget = SelectNextPursuitTarget(policeRace))
        {
            native::ISimable* previousTarget = g_pGame->pPlayer->Session().activeTarget;
            if (selector.RequestSwitch(previousTarget, nextTarget->simable, now))
            {
                g_pGame->pSound->State().m_dwSuppressLostVisualUntil = now + kLostVisualHandoffSuppressionMs;
                static constexpr std::size_t kLineCapacity = 192;
                char line[kLineCapacity]{};
                wsprintfA(
                    line,
                    "police-player target switch requested: " "previous=%p next=%p",
                    previousTarget,
                    nextTarget->simable
                );
                g_pGame->pPlatform->LogMessage(line);
            }
        }
        else
        {
            g_pGame->pPlatform->LogMessage("target switch ignored: no other " "eligible pursued racer");
        }
    }

    if (!selector.HasRequest())
    {
        return;
    }
    if (!g_pGame->pPlayer->Session().IsActive())
    {
        if (!selector.IsInProgress())
        {
            selector.CancelSwitch();
        }
        return;
    }
    if (selector.IsInProgress())
    {
        return;
    }
    if (now - selector.GetRequestedAt() > kTargetSwitchRequestTimeoutMs)
    {
        selector.CancelSwitch();
        g_pGame->pPlatform->LogMessage("police-player target switch request timed out");
        return;
    }

    auto* requested = FindPursuitTarget(selector.GetRequestedTarget());
    if (!requested || !IsSelectablePursuitTarget(*requested, policeRace))
    {
        selector.CancelSwitch();
        g_pGame->pPlatform->LogMessage(
            "police-player target switch cancelled: " "requested racer is no longer eligible"
        );
        return;
    }

    void* existingPursuit = ResolveExistingPursuitForTarget(*requested);
    const CAICopManager copManager = g_pGame->pAI->GetCopManager();
    native::IVehicle* nativeRequest = copManager.GetPursuitRequestVehicle();
    if (!existingPursuit && (!copManager.AllowsNewPursuits() || (nativeRequest && nativeRequest != playerVehicle)))
    {
        // Preserve the old pursuit until the stock one-frame request
        // slot becomes available. This prevents a visible patrol gap.
        return;
    }
    if (!g_pGame->pPursuit->PreparePolicePlayerRequest(playerVehicle, playerSimable))
    {
        selector.CancelSwitch();
        return;
    }

    native::ISimable* previousTarget = selector.GetPreviousTarget();
    native::IPursuit* previousPursuit = g_pGame->pPursuit->Pursuit().NativePursuit();
    g_pGame->pSound->Radio().BeginTargetSwitch(previousPursuit, now);
    g_pGame->pSound->Bullhorn().Clear();
    g_pGame->pPursuit->Pursuit().GetDiagnostics().m_pRadioPromotedPursuit = nullptr;
    g_pGame->pPursuit->Pursuit().GetDiagnostics().m_pRadioPromotionFailure = nullptr;
    g_pGame->pPursuit->Pursuit().GetDiagnostics().m_pBullhornFailure = nullptr;
    g_pGame->pPursuit->ResetBustedAiStopState();
    g_pGame->pPursuit->DetachPlayerFromPursuit(true);
    selector.MarkDispatched();

    const bool dispatched = existingPursuit
                                ? JoinExistingPursuitTarget(playerVehicle, playerSimable, *requested, now)
                                : DispatchNativeCopToSpeedingRacer(playerVehicle, playerSimable, *requested);
    if (!dispatched)
    {
        copManager.ClearPursuitRequestVehicleIf(playerVehicle);
        g_pGame->pPursuit->Pursuit().PendingVehicle().Exchange(nullptr);
        g_pGame->pPursuit->DetachPlayerFromPursuit();
        selector.CancelSwitch();
        RestorePreviousPursuitTarget(playerVehicle, playerSimable, previousTarget, policeRace);
        g_pGame->pPlatform->LogMessage("police-player target switch dispatch failed");
        return;
    }

    g_pGame->pHUD->Hud().GetState().m_szStatusText[0] = '\0';
    g_pGame->pPlatform->LogMessage("police-player detached from previous pursuit " "and dispatched to selected target");
}

void TargetingComponent::RefreshPursuitTargets(native::IVehicle* playerVehicle, native::ISimable* playerSimable)
{
    PursuitTargetContext refreshed[kMaxRaceEntries]{};
    int refreshedCount = 0;
    const std::uint32_t worldGeneration = g_pGame->pWorld->GetGeneration();
    const GRaceStatusView race = g_pGame->pRace->GetStatus();
    if (!race.IsValid())
    {
        g_pGame->pPursuit->Pursuit().TargetCount() = 0;
        g_pGame->pPursuit->Pursuit().FocusTarget() = nullptr;
        return;
    }
    const auto player = g_pGame->pVehicles->GetVehicle(playerVehicle);
    const Vector3* playerPosition = player.GetPosition();
    const int count = race.GetRacerCount();
    for (int i = 0; i < count; ++i)
    {
        const auto racer = race.GetRacer(i);
        native::ISimable* simable = racer.GetSimable();
        if (!simable || simable == playerSimable)
        {
            continue;
        }
        const IVehicleView vehicle = g_pGame->pVehicles->GetSimable(simable).GetVehicle();
        if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed() || (
                !racer.IsAvailablePursuitTarget() && !racer.IsBusted() && !g_pGame->pRace->Race().IsArrestedOpponent(
                    race.GetParameters(),
                    simable
                )) || g_pGame->pRace->Race().IsFinishedOpponent(race.GetParameters(), simable))
        {
            continue;
        }
        auto& target = refreshed[refreshedCount++];
        target.simable = simable;
        target.vehicle = vehicle.GetNativeObject();
        target.worldGeneration = worldGeneration;
        target.worldVehicle = g_pGame->pWorld->TrackVehicle(vehicle);
        target.source = EPursuitTargetSource::Race;
        const auto* previous = PreviousTarget(simable, target.vehicle, worldGeneration);
        if (previous)
        {
            target.RetainArrestState(*previous);
        }
        target.stableRefreshCount = previous && previous->source == EPursuitTargetSource::Race
                                        ? previous->stableRefreshCount + 1u
                                        : 1u;
        if (previous && previous->source == EPursuitTargetSource::Race)
        {
            target.lastPursuitHeat = previous->lastPursuitHeat;
        }
        target.raceIndex = i;
        RefreshTargetVehicleContext(target, vehicle, playerPosition);
    }

    g_pGame->pPursuit->Pursuit().ReplaceTargets(refreshed, refreshedCount);

    if (!FindPursuitTarget(g_pGame->pPursuit->Pursuit().FocusTarget()))
    {
        if (g_pGame->pPursuit->Pursuit().FocusTarget())
        {
            g_pGame->pPlatform->LogMessage("focus racer left the pursuit; selecting another");
        }
        g_pGame->pPursuit->Pursuit().FocusTarget() = nullptr;
        float nearest = std::numeric_limits<float>::max();
        for (int i = 0; i < g_pGame->pPursuit->Pursuit().TargetCount(); ++i)
        {
            if (g_pGame->pPursuit->Pursuit().GetTargets()[i].distanceToPlayerSquared < nearest)
            {
                nearest = g_pGame->pPursuit->Pursuit().GetTargets()[i].distanceToPlayerSquared;
                g_pGame->pPursuit->Pursuit().FocusTarget() = g_pGame->pPursuit->Pursuit().GetTargets()[i].simable;
            }
        }
        if (g_pGame->pPursuit->Pursuit().FocusTarget())
        {
            g_pGame->pPlatform->LogMessage("selected stable AI racer as HUD pursuit focus");
        }
    }
}

native::ISimable* TargetingComponent::SelectStableRacer(native::IVehicle* playerVehicle)
{
    if (FindPursuitTarget(g_pGame->pPursuit->Pursuit().FocusTarget()))
    {
        return g_pGame->pPursuit->Pursuit().FocusTarget();
    }
    RefreshPursuitTargets(playerVehicle, g_pGame->pPlayer->GetSimable().GetNativeObject());
    return g_pGame->pPursuit->Pursuit().FocusTarget();
}

bool TargetingComponent::IsTargetPresentInWorld(const PursuitTargetContext& target)
{
    const auto vehicle = g_pGame->pWorld->ResolveVehicle(target.worldVehicle);
    return vehicle.IsValid() && vehicle.IsActive() && !vehicle.IsDestroyed() && vehicle.GetNativeObject() == target.
           vehicle && vehicle.GetSimable().GetNativeObject() == target.simable;
}

bool TargetingComponent::IsCurrentWorldTarget(const PursuitTargetContext& target, bool requireStable)
{
    if (!g_pGame->pWorld->IsCurrentGeneration(target.worldGeneration) || target.source == EPursuitTargetSource::Unknown
        || (requireStable && target.source == EPursuitTargetSource::FreeRoam && target.stableRefreshCount <
            kStableFreeRoamTargetRefreshes))
    {
        return false;
    }
    return IsTargetPresentInWorld(target);
}

void TargetingComponent::RefreshFreeRoamTargets(native::IVehicle* playerVehicle, native::ISimable* playerSimable)
{
    PursuitTargetContext refreshed[kMaxRaceEntries]{};
    int refreshedCount = 0;
    const DWORD now = GetTickCount();
    const std::uint32_t worldGeneration = g_pGame->pWorld->GetGeneration();
    const auto vehicles = g_pGame->pWorld->GetVehicles();
    const Vector3* playerPosition = g_pGame->pVehicles->GetVehicle(playerVehicle).GetPosition();
    for (int i = 0; i < vehicles.GetCount() && refreshedCount < kMaxRaceEntries; ++i)
    {
        const auto liveVehicle = vehicles.GetVehicle(i);
        native::ISimable* simable = liveVehicle.GetSimable().GetNativeObject();
        if (!simable || simable == playerSimable)
        {
            continue;
        }
        bool duplicate = false;
        for (int j = 0; j < refreshedCount; ++j)
        {
            if (refreshed[j].simable == simable)
            {
                duplicate = true;
                break;
            }
        }
        if (duplicate)
        {
            continue;
        }

        const IVehicleView vehicle = liveVehicle;
        const auto* previous = PreviousTarget(simable, vehicle.GetNativeObject(), worldGeneration);
        const bool retainedArrest = previous && previous->arrestedInFreeRoam;
        if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed() || vehicle.IsPoliceVehicle() || (
                !retainedArrest && !VehicleCanBePursued(vehicle.GetNativeObject())))
        {
            continue;
        }
        auto& target = refreshed[refreshedCount];
        target.simable = simable;
        target.vehicle = vehicle.GetNativeObject();
        target.worldGeneration = worldGeneration;
        target.worldVehicle = g_pGame->pWorld->TrackVehicle(vehicle);
        target.source = EPursuitTargetSource::FreeRoam;
        const bool sameFreeRoamTarget = previous && previous->source == EPursuitTargetSource::FreeRoam;
        target.stableRefreshCount = sameFreeRoamTarget ? previous->stableRefreshCount + 1u : 1u;
        if (previous)
        {
            target.lastPursuitHeat = previous->lastPursuitHeat;
            target.RetainArrestState(*previous);
        }
        const float speed = g_pGame->pVehicles->GetVehicle(target.vehicle).GetAbsoluteSpeed();
        if (!target.arrestedInFreeRoam && std::isfinite(speed) && speed >= g_pGame->pPlatform->Configuration().
            m_fSpeedLimit)
        {
            target.speedingSince = sameFreeRoamTarget && previous->speedingSince != 0 ? previous->speedingSince : now;
            target.violationLastSeen = now;
            target.actionableViolation = target.stableRefreshCount >= kStableFreeRoamTargetRefreshes && now - target.
                                         speedingSince >= g_pGame->pPlatform->Configuration().m_dwDetectionConfirmation;
        }
        target.raceIndex = refreshedCount;
        RefreshTargetVehicleContext(target, vehicle, playerPosition);
        ++refreshedCount;
    }

    g_pGame->pPursuit->Pursuit().ReplaceTargets(refreshed, refreshedCount);
    const auto* focused = FindPursuitTarget(g_pGame->pPursuit->Pursuit().FocusTarget());
    if (!focused || focused->arrestedInFreeRoam)
    {
        g_pGame->pPursuit->Pursuit().FocusTarget() = nullptr;
    }
}

void TargetingComponent::SynchronizeRacerHeat()
{
    const GRaceStatusView race = g_pGame->pRace->GetStatus();
    const bool raceContext = race.IsRacing();
    const auto update = m_racerHeat.Synchronize(
        g_pGame->pPursuit->Pursuit().GetTargets(),
        g_pGame->pPursuit->Pursuit().TargetCount(),
        raceContext,
        raceContext ? race.GetMaximumHeatLevel() : 0.0f
    );
    if (update.m_nAssigned > 0 || update.m_nRangesUpdated > 0)
    {
        static constexpr std::size_t kLineCapacity = 224;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "AI racer Heat synchronized: " "assigned=%ld rangesUpdated=%ld unchanged=%ld unavailable=%ld "
            "failed=%ld context=%s",
            update.m_nAssigned,
            update.m_nRangesUpdated,
            update.m_nUnchanged,
            update.m_nUnavailable,
            update.m_nFailed,
            raceContext ? "race" : "freeroam"
        );
        g_pGame->pPlatform->LogMessage(line);
    }
}

PursuitTargetContext* TargetingComponent::SelectBalancedTarget(
    native::IVehicle* copVehicle,
    bool actionableViolationOnly,
    bool raceTargetsOnly
)
{
    const Vector3* copPosition = g_pGame->pVehicles->GetVehicle(copVehicle).GetPosition();
    PursuitTargetContext* best = nullptr;
    float bestDistance = std::numeric_limits<float>::max();
    const float maximumDistanceSquared = g_pGame->pPlatform->Configuration().m_fDetectionRange * g_pGame->pPlatform->
                                         Configuration().m_fDetectionRange;
    for (int i = 0; i < g_pGame->pPursuit->Pursuit().TargetCount(); ++i)
    {
        auto& target = g_pGame->pPursuit->Pursuit().GetTargets()[i];
        if ((raceTargetsOnly && target.source != EPursuitTargetSource::Race) || target.arrestedInFreeRoam || !
            IsCurrentWorldTarget(target) || (target.source == EPursuitTargetSource::Race && !g_pGame->pRace->
                                             RacerInfoAllowsTarget(target.simable)))
        {
            continue;
        }
        const bool hasOwnPursuit = g_pGame->pAI->GetPursuit(target.pursuit).IsValid() && g_pGame->pAI->GetTarget(
                                       g_pGame->pAI->GetPursuit(target.pursuit).GetTarget().GetNativeObject()
                                   ).GetSimable() == target.simable;
        const auto status = hasOwnPursuit
                                ? g_pGame->pAI->GetPursuit(target.pursuit).GetPursuitStatus()
                                : PursuitStatus::Unknown;
        if (hasOwnPursuit && cpa::nfs::IsCompletedPursuit(
                status,
                g_pGame->pAI->GetPursuit(target.pursuit).IsPerpBusted()
            ))
        {
            continue;
        }
        const bool joiningActivePursuit =
        hasOwnPursuit && (status == PursuitStatus::InitialChase || status == PursuitStatus::BackupRequested);
        // The two-car limit governs starting enforcement, not joining
        // an existing chase. An actively pursued racer need not commit
        // another speeding violation in front of each passing patrol.
        if (actionableViolationOnly && !joiningActivePursuit && (
                (target.source == EPursuitTargetSource::FreeRoam && !target.actionableViolation) || target.assignedCops
                >= kMaximumAutomaticallyAssignedCopsPerTarget))
        {
            continue;
        }
        const Vector3* targetPosition = g_pGame->pVehicles->GetVehicle(target.vehicle).GetPosition();
        const float distance = copPosition && targetPosition
                                   ? DistanceSquared(*copPosition, *targetPosition)
                                   : target.distanceToPlayerSquared;
        if (actionableViolationOnly && (distance > maximumDistanceSquared || !IsRacerDetected(target.vehicle)))
        {
            continue;
        }
        if (!best || target.assignedCops < best->assignedCops || (
                target.assignedCops == best->assignedCops && distance < bestDistance))
        {
            best = &target;
            bestDistance = distance;
        }
    }
    return best;
}

void TargetingComponent::RefreshNativePursuitState()
{
    for (int i = 0; i < g_pGame->pPursuit->Pursuit().TargetCount(); ++i)
    {
        auto& target = g_pGame->pPursuit->Pursuit().GetTargets()[i];
        if (target.milestonePursuit != target.pursuit)
        {
            target.milestonePursuit = target.pursuit;
            target.milestoneProfile = 0u;
            target.milestoneBin = 0u;
            target.milestoneJoinedAt = -1.0f;
            target.milestoneArrest = {};
        }
        if (!target.pursuit)
        {
            continue;
        }
        // Preserve the last live level before native arrest cleanup changes Heat.
        if (!cpa::nfs::IsCompletedPursuit(
            g_pGame->pAI->GetPursuit(target.pursuit).GetPursuitStatus(),
            g_pGame->pAI->GetPursuit(target.pursuit).IsPerpBusted()
        ))
        {
            const float heat = g_pGame->pAI->FindPerpetrator(g_pGame->pVehicles->GetVehicle(target.vehicle)).GetHeat();
            if (std::isfinite(heat) && heat >= 1.0f)
            {
                target.lastPursuitHeat = heat;
            }
        }
        const int nativeCopCount = g_pGame->pAI->GetPursuit(target.pursuit).GetNumCops();
        target.nativeCopCount = nativeCopCount >= 0 && nativeCopCount <= kMaxActiveVehicleComponents
                                    ? nativeCopCount
                                    : 0;
        const float cooldownSeconds = g_pGame->pAI->GetPursuit(target.pursuit).GetCoolDownTimeRemaining();
        target.cooldownSecondsRemaining = std::isfinite(cooldownSeconds) && cooldownSeconds >= 0.0f
                                              ? cooldownSeconds
                                              : 0.0f;
        const float elapsedSeconds = g_pGame->pAI->GetPursuit(target.pursuit).GetPursuitDuration();
        const auto nativePursuit = g_pGame->pAI->GetPursuit(target.pursuit);
        float observedSeconds = -1.0f;
        int observedLosses = -1;
        const bool statistics = nativePursuit.ReadOutcomeStatistics(observedSeconds, observedLosses) && std::isfinite(
                                    observedSeconds
                                ) && observedSeconds >= 0.0f;
        const bool live = nativePursuit.IsValid() && !nfs::IsCompletedPursuit(
                              nativePursuit.GetPursuitStatus(),
                              nativePursuit.IsPerpBusted()
                          );
        const bool playerParticipating = g_pGame->pPlayer->Session().IsActive() && g_pGame->pPlayer->Session().
                                         activeTarget == target.simable && g_pGame->pFrontend->PoliceCareerMenu().
                                         HasActivePoliceCareer() && g_pGame->pCareer->PoliceCareerProfile().
                                                                             HasActivePoliceProfile() &&
                                         // Free-roam pursuit starts do not establish a GRaceStatus career
                                         // context. Restrict that context check to actual races.
                                         (!g_pGame->pRace->GetStatus().IsRacing() || g_pGame->pRace->GetStatus().
                                          GetContext() == nfs::RaceContext::Career);
        if (live && playerParticipating && target.milestoneJoinedAt == -1.0f && statistics)
        {
            auto& profile = g_pGame->pCareer->PoliceCareerProfile();
            target.milestoneJoinedAt = observedSeconds;
            target.milestoneProfile = profile.ActiveIdentity();
            const auto state = profile.State();
            target.milestoneBin = state.nCurrentBin;
            target.milestoneArrest.assignment = state.nTrackedMilestone;
        }
        if (live && target.milestoneJoinedAt >= 0.0f && statistics && observedSeconds < target.milestoneJoinedAt)
        {
            // A live task reset cannot restart an attempt for free. Terminal
            // cleanup may reset the native clock; keep the last live snapshot then.
            target.milestoneJoinedAt = -2.0f;
            target.milestoneArrest.seconds = -1.0f;
        }
        if (target.milestoneJoinedAt >= 0.0f && statistics)
        {
            target.milestoneArrest.seconds = std::max(
                target.milestoneArrest.seconds,
                observedSeconds - target.milestoneJoinedAt
            );
            if (live)
            {
                target.milestoneArrest.heat = target.lastPursuitHeat;
                if (observedLosses >= 0)
                {
                    target.milestoneArrest.copsDestroyed = std::max(
                        target.milestoneArrest.copsDestroyed,
                        observedLosses
                    );
                }
            }
        }
        target.pursuitElapsedSeconds = std::isfinite(elapsedSeconds) && elapsedSeconds >= 0.0f ? elapsedSeconds : 0.0f;
        const float arrestProgress = g_pGame->pAI->GetPursuit(target.pursuit).GetArrestProgress();
        target.arrestProgress = std::isfinite(arrestProgress) && arrestProgress >= 0.0f ? arrestProgress : 0.0f;
        target.inSight = g_pGame->pAI->GetPursuit(target.pursuit).IsPerpInSight();
        target.canShowBusted = g_pGame->pAI->GetPursuit(target.pursuit).PursuitMeterCanShowBusted();
    }
}

void TargetingComponent::RetargetAllCops(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    native::ISimable* racer
)
{
    (void)playerVehicle;
    native::IPursuit* pursuit = g_pGame->pAI->GetPursuit(g_pGame->pPursuit->Pursuit().NativePursuit()).IsValid()
                                    ? g_pGame->pPursuit->Pursuit().NativePursuit()
                                    : nullptr;
    native::AITarget* globalTarget =
    pursuit ? g_pGame->pAI->GetPursuit(pursuit).GetTarget().GetNativeObject() : nullptr;
    if (racer)
    {
        g_pGame->pAI->GetTarget(globalTarget).Acquire(racer);
    }
    else if (g_pGame->pAI->GetTarget(globalTarget).GetSimable() == playerSimable)
    {
        g_pGame->pAI->GetTarget(globalTarget).Clear();
    }
    RepairCopTargets(playerSimable);
}

void TargetingComponent::ObserveRaceCopAssignments()
{
    const auto race = g_pGame->pRace->GetStatus();
    if (!g_pGame->pPursuit->PoliceRuntimeHooksActive() || !race.IsActivelyRacing() || !race.GetParameters())
    {
        ResetRaceCopAssignments();
        return;
    }
    const auto generation = g_pGame->pWorld->GetGeneration();
    if (m_copAssignmentRace != race.GetParameters() || m_copAssignmentGeneration != generation)
    {
        ResetRaceCopAssignments();
        m_copAssignmentRace = race.GetParameters();
        m_copAssignmentGeneration = generation;
    }
    const auto roster = g_pGame->pAI->GetCopManager().GetPoliceVehicleRoster();
    m_raceCopAssignments.erase(
        std::remove_if(
            m_raceCopAssignments.begin(),
            m_raceCopAssignments.end(),
            [&](const RaceCopAssignment& entry)
            {
                const auto cop = g_pGame->pWorld->ResolveVehicle(entry.cop);
                return !cop.IsValid() || !cop.IsActive() || cop.IsDestroyed() || !roster.
                       Contains(cop.GetNativeObject());
            }
        ),
        m_raceCopAssignments.end()
    );

    for (int i = 0; i < roster.GetCount(); ++i)
    {
        const auto cop = g_pGame->pVehicles->GetVehicle(roster.GetVehicle(i));
        const auto ai = cop.GetAIVehiclePtr();
        if (!cop.IsValid() || !cop.IsActive() || cop.IsDestroyed() || cop.GetNativeObject() == g_pGame->pPlayer->
            PolicePlayer().GetVehicle() || !ai.IsPoliceCar())
        {
            continue;
        }
        const auto reference = g_pGame->pWorld->TrackVehicle(cop);
        if (!reference.handle)
        {
            continue;
        }
        auto entry = std::find_if(
            m_raceCopAssignments.begin(),
            m_raceCopAssignments.end(),
            [&](const RaceCopAssignment& value)
            {
                return value.cop.handle == reference.handle && value.cop.generation == reference.generation;
            }
        );
        const auto pursuit = ai.GetPursuit();
        auto* offender = pursuit.IsValid() ? pursuit.GetTargetSimable() : ai.GetTarget().GetSimable();
        if (entry == m_raceCopAssignments.end())
        {
            if (!race.ContainsRacer(offender))
            {
                continue;
            }
            m_raceCopAssignments.push_back({reference, {}, false});
            entry = m_raceCopAssignments.end() - 1;
        }
        if (race.ContainsRacer(offender) && !entry->awaitingReplacement)
        {
            entry->target = g_pGame->pWorld->TrackVehicle(g_pGame->pVehicles->GetSimable(offender).GetVehicle());
        }
        const auto previous = g_pGame->pWorld->ResolveVehicle(entry->target).GetSimable().GetNativeObject();
        const auto* tracked = FindPursuitTarget(previous);
        const bool arrested = previous && (race.FindRacer(previous).IsBusted() || g_pGame->pRace->Race().
                                           IsArrestedOpponent(race.GetParameters(), previous) || (
                                               tracked && tracked->arrestedInFreeRoam) || (
                                               pursuit.IsValid() && offender == previous && (
                                                   pursuit.IsPerpBusted() || pursuit.GetPursuitStatus() ==
                                                   PursuitStatus::Busted)));
        entry->awaitingReplacement = entry->awaitingReplacement || arrested;
        // Only actual membership completes an asynchronous manager request.
        if (entry->awaitingReplacement && pursuit.IsValid() && offender != previous && race.ContainsRacer(offender) &&
            g_pGame->pRace->RacerInfoAllowsTarget(offender) && !cpa::nfs::IsCompletedPursuit(
                pursuit.GetPursuitStatus(),
                pursuit.IsPerpBusted()
            ))
        {
            entry->target = g_pGame->pWorld->TrackVehicle(g_pGame->pVehicles->GetSimable(offender).GetVehicle());
            entry->awaitingReplacement = false;
            g_pGame->pPlatform->LogMessage("race AI cop joined replacement pursuit after arrest");
        }
    }
}

void TargetingComponent::ResetRaceCopAssignments()
{
    m_raceCopAssignments.clear();
    m_copAssignmentRace = nullptr;
    m_copAssignmentGeneration = 0;
}

bool TargetingComponent::DispatchCopToTarget(native::IVehicle* vehicle, PursuitTargetContext& target)
{
    const auto cop = g_pGame->pVehicles->GetVehicle(vehicle);
    const auto ai = cop.GetAIVehiclePtr();
    const auto manager = g_pGame->pAI->GetCopManager();
    if (!ai.IsPoliceCar() || !IsCurrentWorldTarget(target) || target.arrestedInFreeRoam || (
            target.source == EPursuitTargetSource::Race && !g_pGame->pRace->RacerInfoAllowsTarget(target.simable)))
    {
        return false;
    }
    const auto next = g_pGame->pAI->GetPursuit(ResolveExistingPursuitForTarget(target));
    // Leave another unit's one-frame request intact, including PlayerCar's.
    if (!next.IsValid() && (!manager.AllowsNewPursuits() || (
                                manager.GetPursuitRequestVehicle() && manager.GetPursuitRequestVehicle() != vehicle)))
    {
        return false;
    }
    const auto previous = ai.GetPursuit();
    if (next.IsValid() && previous.GetNativeObject() == next.GetNativeObject())
    {
        return true; // Already counted by RepairCopTargets; do not add twice.
    }
    if (previous.IsValid() && previous.GetNativeObject() != next.GetNativeObject() && !previous.RemoveVehicle(vehicle))
    {
        return false;
    }
    if (next.IsValid())
    {
        if (next.AddVehicle(vehicle))
        {
            manager.ClearPursuitRequestVehicleIf(vehicle);
            ++target.assignedCops;
            return true;
        }
        return false;
    }
    // StartPursuit sets inPursuit too early for PursuitRequest. Arm the
    // personal AITarget while idle; native AddVehicle will start the chase.
    if (!ai.StartPatrol())
    {
        return false;
    }
    ai.GetTarget().Acquire(target.simable);
    if (ai.GetTarget().IsActive() && ai.GetTarget().GetSimable() == target.simable && manager.SetPursuitRequestVehicle(
            vehicle
        ))
    {
        ++target.assignedCops;
    }
    return false; // queued is not joined; retain the hand-off until confirmed
}

PursuitTargetContext* TargetingComponent::ResolveContinuedPursuitTarget()
{
    if (!g_pGame->pPursuit->PursuitContinuation().IsResolving())
    {
        return nullptr;
    }

    const auto& snapshot = g_pGame->pPursuit->PursuitContinuation().GetSnapshot();
    PursuitTargetContext* best = nullptr;
    float bestDistanceSquared = std::numeric_limits<float>::max();
    const Vector3 previousPosition{snapshot.m_fPositionX, snapshot.m_fPositionY, snapshot.m_fPositionZ};
    for (int index = 0; index < g_pGame->pPursuit->Pursuit().TargetCount(); ++index)
    {
        auto& target = g_pGame->pPursuit->Pursuit().GetTargets()[index];
        if (!IsCurrentWorldTarget(target))
        {
            continue;
        }
        const auto vehicle = g_pGame->pVehicles->GetVehicle(target.vehicle);
        const Vector3* position = vehicle.GetPosition();
        if (!g_pGame->pPursuit->PursuitContinuation().Matches(
            target.simable,
            vehicle.GetVehicleName(),
            position ? &position->x : nullptr,
            kPursuitContinuationResolveRangeMeters * kPursuitContinuationResolveRangeMeters
        ))
        {
            continue;
        }
        if (target.simable == snapshot.m_pTransientSimable)
        {
            return &target;
        }
        const float distanceSquared = snapshot.m_bHasPosition && position
                                          ? DistanceSquared(previousPosition, *position)
                                          : target.distanceToPlayerSquared;
        if (!best || distanceSquared < bestDistanceSquared)
        {
            best = &target;
            bestDistanceSquared = distanceSquared;
        }
    }
    return best;
}

PursuitTargetContext* TargetingComponent::SelectNextPursuitTarget(bool policeRace)
{
    const int targetCount = g_pGame->pPursuit->Pursuit().TargetCount();
    if (targetCount < kMinimumTargetsForSwitch)
    {
        return nullptr;
    }

    native::ISimable* anchor = g_pGame->pPursuit->Pursuit().GetTargetSelector().HasRequest()
                                   ? g_pGame->pPursuit->Pursuit().GetTargetSelector().GetRequestedTarget()
                                   : g_pGame->pPlayer->Session().IsActive()
                                   ? g_pGame->pPlayer->Session().activeTarget
                                   : g_pGame->pPursuit->Pursuit().FocusTarget();
    int anchorIndex = -1;
    for (int i = 0; i < targetCount; ++i)
    {
        if (g_pGame->pPursuit->Pursuit().GetTargets()[i].simable == anchor)
        {
            anchorIndex = i;
            break;
        }
    }

    for (int offset = 1; offset <= targetCount; ++offset)
    {
        const int index = (anchorIndex + offset + targetCount) % targetCount;
        auto& target = g_pGame->pPursuit->Pursuit().GetTargets()[index];
        if (target.simable != anchor && IsSelectablePursuitTarget(target, policeRace))
        {
            return &target;
        }
    }
    return nullptr;
}

const PursuitTargetContext* TargetingComponent::PreviousTarget(
    native::ISimable* simable,
    native::IVehicle* vehicle,
    std::uint32_t worldGeneration
)
{
    auto* previous = FindPursuitTarget(simable);
    return previous && previous->vehicle == vehicle && previous->worldGeneration == worldGeneration && g_pGame->pWorld->
           ResolveVehicle(previous->worldVehicle).GetNativeObject() == vehicle
               ? previous
               : nullptr;
}

bool TargetingComponent::VehicleCanBePursued(native::IVehicle* vehicle)
{
    return g_pGame->pVehicles->GetVehicle(vehicle).GetPerpetrator() != nullptr;
}

bool TargetingComponent::IsPoliceVehicle(native::IVehicle* vehicle, native::IVehicleAI* ai)
{
    return ai && (g_pGame->pAI->GetVehicleAI(ai).IsPoliceUnit() || g_pGame->pVehicles->IsPoliceName(
                      g_pGame->pVehicles->GetVehicle(vehicle).GetVehicleName()
                  ));
}

void TargetingComponent::RepairCopTargets(native::ISimable* playerSimable)
{
    ObserveRaceCopAssignments();
    for (int i = 0; i < g_pGame->pPursuit->Pursuit().TargetCount(); ++i)
    {
        g_pGame->pPursuit->Pursuit().GetTargets()[i].assignedCops = 0;
    }

    const auto vehicles = g_pGame->pWorld->GetVehicles();
    // Count valid native assignments first. This makes new/incorrect cops
    // choose the least-covered racer instead of all selecting racer zero.
    for (int i = 0; i < vehicles.GetCount(); ++i)
    {
        const auto liveVehicle = vehicles.GetVehicle(i);
        if (!liveVehicle.IsValid() || !liveVehicle.IsActive() || liveVehicle.IsDestroyed())
        {
            continue;
        }
        native::ISimable* simable = liveVehicle.GetSimable().GetNativeObject();
        native::IVehicle* vehicle = liveVehicle.GetNativeObject();
        native::IVehicleAI* ai = vehicle
                                     ? g_pGame->pVehicles->GetVehicle(vehicle).GetAIVehiclePtr().GetNativeObject()
                                     : nullptr;
        if (simable == playerSimable || !IsPoliceVehicle(vehicle, ai))
        {
            continue;
        }
        const auto pursuit = g_pGame->pAI->GetVehicleAI(ai).GetPursuit();
        // A personal AITarget (and flashing lights) does not prove membership.
        native::ISimable* assignedSimable = pursuit.IsValid() ? pursuit.GetTargetSimable() : nullptr;
        auto* assigned = FindPursuitTarget(assignedSimable);
        if (assigned)
        {
            ++assigned->assignedCops;
        }
    }

    int policeCount = 0;
    for (int i = 0; i < vehicles.GetCount(); ++i)
    {
        const auto liveVehicle = vehicles.GetVehicle(i);
        if (!liveVehicle.IsValid() || !liveVehicle.IsActive() || liveVehicle.IsDestroyed())
        {
            continue;
        }
        native::ISimable* simable = liveVehicle.GetSimable().GetNativeObject();
        native::IVehicle* vehicle = liveVehicle.GetNativeObject();
        native::IVehicleAI* ai = vehicle
                                     ? g_pGame->pVehicles->GetVehicle(vehicle).GetAIVehiclePtr().GetNativeObject()
                                     : nullptr;
        if (simable == playerSimable || !IsPoliceVehicle(vehicle, ai))
        {
            continue;
        }
        ++policeCount;
        const auto copAi = g_pGame->pAI->GetVehicleAI(ai);
        // Helicopters remain native pursuit participants, but their goals and
        // lifecycle must not pass through AICopCar patrol/target repair.
        if (!copAi.IsPoliceCar())
        {
            continue;
        }
        if (copAi.HasGoal("AIGoalStaticRoadBlock") || copAi.HasGoal("AIGoalHeliRoadBlock"))
        {
            // Native roadblock AI owns formation, release and chase hand-off.
            continue;
        }
        const auto reference = g_pGame->pWorld->TrackVehicle(liveVehicle);
        auto handoff = std::find_if(
            m_raceCopAssignments.begin(),
            m_raceCopAssignments.end(),
            [&](const RaceCopAssignment& entry)
            {
                return entry.cop.handle == reference.handle && entry.cop.generation == reference.generation;
            }
        );
        if (handoff != m_raceCopAssignments.end() && handoff->awaitingReplacement)
        {
            // Radio assignment within this race does not require the next
            // racer to pass through this cop's local detection radius again.
            auto* replacement = SelectBalancedTarget(vehicle, false, true);
            if (replacement && replacement->source == EPursuitTargetSource::Race && g_pGame->pRace->
                RacerInfoAllowsTarget(replacement->simable))
            {
                if (DispatchCopToTarget(vehicle, *replacement))
                {
                    handoff->target = replacement->worldVehicle;
                    handoff->awaitingReplacement = false;
                    g_pGame->pPlatform->LogMessage("race AI cop transferred to replacement pursuit after arrest");
                }
            }
            else
            {
                const auto previous = copAi.GetPursuit();
                if (!previous.IsValid() || previous.RemoveVehicle(vehicle))
                {
                    g_pGame->pAI->GetCopManager().ClearPursuitRequestVehicleIf(vehicle);
                    if (copAi.StartPatrol())
                    {
                        liveVehicle.SetPoliceLights(false);
                    }
                }
            }
            continue;
        }

        const auto currentPursuit = copAi.GetPursuit();
        if (!g_pGame->pRace->GetStatus().IsActivelyRacing() && currentPursuit.IsValid() && cpa::nfs::IsCompletedPursuit(
                currentPursuit.GetPursuitStatus(),
                currentPursuit.IsPerpBusted()
            ))
        {
            // A completed free-roam pursuit must release its AI units back to
            // traffic. Do not immediately transfer them to another registered
            // racer: the native patrol goal owns their next encounter.
            currentPursuit.RemoveVehicle(vehicle);
            g_pGame->pAI->GetCopManager().ClearPursuitRequestVehicleIf(vehicle);
            if (copAi.StartPatrol())
            {
                liveVehicle.SetPoliceLights(false);
            }
            continue;
        }

        if (!currentPursuit.IsValid())
        {
            // Traffic-created police cars can arrive with a stale personal
            // target or emergency equipment state. Establish the stock patrol
            // goal before considering a new, locally observed violation.
            if (copAi.HasGoal("AIGoalPatrol") || copAi.StartPatrol())
            {
                liveVehicle.SetPoliceLights(false);
            }
        }
        else if (copAi.HasGoal("AIGoalPatrol"))
        {
            liveVehicle.SetPoliceLights(false);
        }


        native::AITarget* personalTarget = g_pGame->pAI->GetVehicleAI(ai).GetTarget().GetNativeObject();
        native::ISimable* assignedSimable = g_pGame->pAI->GetTarget(personalTarget).GetSimable();
        if (!assignedSimable)
        {
            // A collision reaction may have enabled emergency equipment
            // without creating a pursuit target. Restore patrol after the
            // native reaction has returned; StartPatrol alone leaves glare on.
            if (!currentPursuit.IsValid())
            {
                if (copAi.HasGoal("AIGoalPatrol") || copAi.StartPatrol())
                {
                    liveVehicle.SetPoliceLights(false);
                }
            }
            // Join a nearby active chase, or start enforcement for a
            // confirmed violation. Ordinary traffic does not start a pursuit.
            auto* offender = SelectBalancedTarget(vehicle, true);
            if (offender)
            {
                DispatchCopToTarget(vehicle, *offender);
            }
            continue;
        }
        auto* assignedTarget = FindPursuitTarget(assignedSimable);
        if (assignedTarget && !assignedTarget->arrestedInFreeRoam)
        {
            const auto pursuit = copAi.GetPursuit();
            if (!pursuit.IsValid() || pursuit.GetTargetSimable() != assignedSimable)
            {
                // Retry goal-only assignments until the native manager has
                // actually registered this unit in the offender's pursuit.
                DispatchCopToTarget(vehicle, *assignedTarget);
            }
            continue;
        }
        if (!assignedTarget && assignedSimable != playerSimable && IsUsableRacer(assignedSimable))
        {
            continue;
        }

        auto* replacement = SelectBalancedTarget(vehicle);
        if (replacement)
        {
            DispatchCopToTarget(vehicle, *replacement);
        }
        else
        {
            // Retire the old pursuit driving goal as well as its target.
            if (copAi.StartPatrol())
            {
                liveVehicle.SetPoliceLights(false);
            }
        }
    }

    if (g_pGame->pPlatform->Configuration().m_bDebugLog && (
            policeCount != g_pGame->pPursuit->Pursuit().GetDiagnostics().m_nLastCopCount || g_pGame->pPursuit->Pursuit()
            .TargetCount() != g_pGame->pPursuit->Pursuit().GetDiagnostics().m_nLastTargetCount))
    {
        static constexpr std::size_t kLineCapacity = 160;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "pursuit registry: racers=%ld police=%ld",
            g_pGame->pPursuit->Pursuit().TargetCount(),
            policeCount
        );
        g_pGame->pPlatform->LogMessage(line);
        g_pGame->pPursuit->Pursuit().GetDiagnostics().m_nLastCopCount = policeCount;
        g_pGame->pPursuit->Pursuit().GetDiagnostics().m_nLastTargetCount = g_pGame->pPursuit->Pursuit().TargetCount();
    }
    RefreshNativePursuitState();
}
} // namespace cpa::runtime
