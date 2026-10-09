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
    if (!g_pGame->pRace->IsPoliceArrestRaceActive()
        || (!g_pGame->pPursuit->ReadStatus().IsActive() && !g_pGame->pPursuit->ReadStatus().IsJoining()))
    {
        return;
    }

    native::ISimable* targetSimable = g_pGame->pPursuit->ReadStatus().IsActive()
        ? g_pGame->pPursuit->ReadStatus().activeTarget
        : g_pGame->pPursuit->ReadStatus().candidateTarget;
    if (!g_pGame->pPlatform->pMemory->IsReadable(targetSimable))
    {
        return;
    }
    const IVehicleView vehicle = g_pGame->pVehicles->GetSimable(targetSimable).GetVehicle();
    if (!vehicle.IsValid())
    {
        return;
    }
    const PursuitTargetContext* target = FindMutableTarget(targetSimable);
    const Vector3* position = vehicle.GetPosition();
    g_pGame->pPursuit->GetMutableContinuation().Observe(
        targetSimable,
        vehicle.GetVehicleName(),
        target ? target->raceIndex : -1,
        position ? &position->x : nullptr,
        g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().canSeeTarget,
        g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().withinEngagementRadius);
}

bool TargetingComponent::SuspendPoliceRacePursuit(EPolicePursuitTransitionReason reason, DWORD now)
{
    ObservePoliceRacePursuitContinuation();
    if (!g_pGame->pPursuit->GetMutableContinuation().Suspend(reason, g_pGame->pWorld->GetGeneration(), now))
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
    if (!g_pGame->pWorld->IsAvailable() || !raceStatus.IsFreeroam()
        || !g_pGame->pPursuit->GetMutableContinuation().IsPending())
    {
        return false;
    }

    if (g_pGame->pPursuit->GetMutableContinuation().IsSuspended())
    {
        // A post-race frontend can replace the gameplay HUD without
        // exposing an intermediate loading tick. Resume once Free Roam is
        // driving again, without manufacturing a new world generation.
        if (!g_pGame->pPursuit->GetMutableContinuation().BeginResolve(g_pGame->pWorld->GetGeneration(), now, true))
        {
            return true;
        }
        g_pGame->pUI->pHUD->SetPolicePlayerMinimapClassification(true);
        g_pGame->pPlatform->LogMessage("resolving suspended police pursuit in Free Roam");
    }

    if (g_pGame->pPursuit->GetMutableContinuation().IsJoinPending())
    {
        void* continuedTarget = g_pGame->pPursuit->GetMutableContinuation().GetSnapshot().m_pResolvedSimable;
        if (g_pGame->pPursuit->ReadStatus().IsActive()
            && g_pGame->pPursuit->GetMutableContinuation().IsJoinedTarget(g_pGame->pPursuit->ReadStatus().activeTarget))
        {
            g_pGame->pPursuit->GetMutableContinuation().Complete();
            g_pGame->pPlatform->LogMessage("police pursuit continued after race transition");
            return false;
        }
        if (g_pGame->pPursuit->ReadStatus().HasJoinFailed() || g_pGame->pPursuit->GetMutablePursuit().HasNativeJoinFailed())
        {
            if (static_cast<LONG>(g_pGame->pPursuit->GetMutablePursuit().GetJoinFailureUntil() - now) > 0)
            {
                return true;
            }
            g_pGame->pPursuit->ResetParticipation();
            g_pGame->pPursuit->GetMutablePursuit().HasNativeJoinFailed() = false;
            g_pGame->pPursuit->GetMutablePursuit().GetJoinFailureUntil() = 0;
            g_pGame->pPursuit->GetMutableContinuation().ReturnToResolve();
            g_pGame->pPlatform->LogMessage("retrying continued police pursuit join");
        }
        else if (
            !g_pGame->pPursuit->ReadStatus().IsJoining()
            && (!g_pGame->pPursuit->ReadStatus().IsActive()
                || g_pGame->pPursuit->ReadStatus().activeTarget != continuedTarget))
        {
            g_pGame->pPursuit->GetMutableContinuation().ReturnToResolve();
        }
        else
        {
            return true;
        }
    }

    if (g_pGame->pPursuit->GetMutableContinuation().HasResolveTimedOut(now, kPursuitContinuationResolveTimeoutMs))
    {
        g_pGame->pPursuit->GetMutableContinuation().Reset();
        g_pGame->pPlatform->LogMessage("continued police pursuit cancelled: " "suspect did not enter Free Roam world");
        return false;
    }

    PursuitTargetContext* target = ResolveContinuedPursuitTarget();
    if (!target)
    {
        return true;
    }

    m_targets.GetFocusTarget() = target->vehicle.GetNativeSimable();
    m_targets.GetDetection().ClearAcceptedOffender();
    if (!g_pGame->pPursuit->RequestJoin(playerVehicle, playerSimable, *target))
    {
        return true;
    }
    g_pGame->pPursuit->GetMutableContinuation().MarkJoinPending(target->vehicle.GetNativeSimable());
    g_pGame->pUI->pHUD->ClearTargetStatus();
    g_pGame->pPlatform->LogMessage("continued suspect dispatched to PlayerCar " "without a new manual request");
    return true;
}

PursuitTargetContext* TargetingComponent::ResolveContinuedPursuitTarget()
{
    if (!g_pGame->pPursuit->GetMutableContinuation().IsResolving())
    {
        return nullptr;
    }

    const auto& snapshot = g_pGame->pPursuit->GetMutableContinuation().GetSnapshot();
    PursuitTargetContext* best = nullptr;
    float bestDistanceSquared = std::numeric_limits<float>::max();
    const Vector3 previousPosition{snapshot.m_fPositionX, snapshot.m_fPositionY, snapshot.m_fPositionZ};
    for (int index = 0; index < m_targets.GetTargetCount(); ++index)
    {
        auto& target = m_targets.GetTargets()[index];
        if (!IsCurrentWorldTarget(target))
        {
            continue;
        }
        const auto& vehicle = target.vehicle;
        Vector3 positionValue{};
        const Vector3* position = vehicle.TryGetPosition(positionValue) ? &positionValue : nullptr;
        if (!g_pGame->pPursuit->GetMutableContinuation().Matches(
                target.vehicle.GetNativeSimable(),
                vehicle.GetVehicleName(),
                position ? &position->x : nullptr,
                kPursuitContinuationResolveRangeMeters * kPursuitContinuationResolveRangeMeters))
        {
            continue;
        }
        if (target.vehicle.GetNativeSimable() == snapshot.m_pTransientSimable)
        {
            return &target;
        }
        const float distanceSquared = snapshot.m_bHasPosition && position
                                          ? CalculateDistanceSquared(previousPosition, *position)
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
