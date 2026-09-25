#include "pursuit/targeting_component.hpp"
#include "game/game.hpp"
#include "pursuit/pursuit_constants.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace cpa::runtime
{
using nfs::GRaceStatusView;
using nfs::IVehicleView;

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
    g_pGame->pHUD->ClearTargetStatus();
    g_pGame->pPlatform->LogMessage("continued suspect dispatched to PlayerCar " "without a new manual request");
    return true;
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
} // namespace cpa::runtime
