#include "pursuit/targeting_component.hpp"
#include "game/game.hpp"
#include "audio/audio_constants.hpp"
#include "platform/platform_constants.hpp"
#include "pursuit/pursuit_constants.hpp"
#include "race/race_constants.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace cpa::runtime
{
using nfs::CAICopManager;
using nfs::GRaceStatusView;
using nfs::IVehicleView;
using nfs::PursuitStatus;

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
        target.distanceToPlayerSquared = CalculateDistanceSquared(*playerPosition, *position);
    }
}
} // namespace

bool TargetingComponent::IsSelectablePursuitTarget(const PursuitTargetContext& target, bool policeRace)
{
    if (target.arrestedInFreeRoam || !IsCurrentWorldTarget(target))
    {
        return false;
    }

    const auto pursuitView = g_pGame->pPursuit->GetPursuit(target.pursuit);
    if (policeRace)
    {
        if (g_pGame->pRace->IsResolvedRaceOpponent(target.vehicle.GetNativeSimable()))
        {
            return false;
        }
        if (!pursuitView.IsValid())
        {
            return true;
        }
        if (pursuitView.GetTargetSimable() != target.vehicle.GetNativeSimable()
            || cpa::nfs::IsCompletedPursuit(pursuitView.GetPursuitStatus(), pursuitView.IsPerpBusted()))
        {
            return false;
        }

        // A live task can have zero cops after PlayerCar switches away.
        // Rejoin through AddVehicle rather than the manager's new-task slot.
        return true;
    }

    if (!pursuitView.IsValid()
        || pursuitView.GetTargetSimable() != target.vehicle.GetNativeSimable())
    {
        return false;
    }
    return !cpa::nfs::IsCompletedPursuit(pursuitView.GetPursuitStatus(), pursuitView.IsPerpBusted());
}

void TargetingComponent::RestorePreviousPursuitTarget(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    native::ISimable* previousTarget,
    bool policeRace
)
{
    auto* previous = FindMutableTarget(previousTarget);
    if (!previous || !IsSelectablePursuitTarget(*previous, policeRace)
        || !(
            ResolveExistingPursuitForTarget(*previous)
                ? g_pGame->pPursuit->JoinExistingPursuitTarget(playerVehicle, playerSimable, *previous, GetTickCount())
                : g_pGame->pPursuit->RequestJoin(playerVehicle, playerSimable, *previous)))
    {
        g_pGame->pPlatform->LogMessage("police-player target switch rollback " "could not restore previous pursuit");
        return;
    }

    m_targets.GetFocusTarget() = previousTarget;
    g_pGame->pPlatform->LogMessage("police-player target switch rolled back " "to previous pursuit");
}

void TargetingComponent::UpdatePursuitTargetSelection(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    bool policeRace,
    DWORD now
)
{
    auto& selector = g_pGame->pPursuit->GetMutablePursuit().GetTargetSelector();
    const bool keyDown = g_pGame->pPlatform->GetConfiguration().m_nNextTargetKey > 0 && (GetAsyncKeyState(
                             g_pGame->pPlatform->GetConfiguration().m_nNextTargetKey
                         ) & platform::KeyDownMask) != 0;
    const bool keyPressed = selector.ObserveNextKey(keyDown);

    if (g_pGame->pSound->IsGameAudioPaused())
    {
        return;
    }

    if (keyPressed && !selector.HasRequest())
    {
        if (policeRace && !g_pGame->pPursuit->ReadStatus().IsActive() && !g_pGame->pPursuit->ReadStatus().IsJoining()
            && !g_pGame->pPursuit->ReadStatus().HasJoinFailed())
        {
            if (auto* nextTarget = SelectNextPursuitTarget(true))
            {
                m_targets.GetFocusTarget() = nextTarget->vehicle.GetNativeSimable();
                g_pGame->pUI->pHUD->ClearTargetStatus();
                g_pGame->pPlatform->LogMessage("next race pursuit candidate selected; waiting for H");
            }
        }
        else if (!g_pGame->pPursuit->ReadStatus().IsActive() || !g_pGame->pPursuit->IsPlayerPursuitPresentationActive())
        {
            g_pGame->pPlatform->LogMessage("target switch ignored outside an " "active police pursuit");
        }
        else if (auto* nextTarget = SelectNextPursuitTarget(policeRace))
        {
            native::ISimable* previousTarget = g_pGame->pPursuit->ReadStatus().activeTarget;
            if (selector.RequestSwitch(previousTarget, nextTarget->vehicle.GetNativeSimable(), now))
            {
                g_pGame->pSound->SuppressLostVisualUntil(now + kLostVisualHandoffSuppressionMs);
                static constexpr std::size_t kLineCapacity = 192;
                char line[kLineCapacity]{};
                wsprintfA(
                    line,
                    "police-player target switch requested: " "previous=%p next=%p",
                    previousTarget,
                    nextTarget->vehicle.GetNativeSimable()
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
    if (!g_pGame->pPursuit->ReadStatus().IsActive())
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

    auto* requested = FindMutableTarget(selector.GetRequestedTarget());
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
    native::IPursuit* previousPursuit = g_pGame->pPursuit->GetMutablePursuit().GetNativePursuit();
    g_pGame->pSound->GetRadio().BeginTargetSwitch(previousPursuit, now);
    g_pGame->pSound->GetBullhorn().Clear();
    g_pGame->pSound->ResetRadioDiagnostics();
    g_pGame->pSound->ClearBullhornDiagnostic();
    g_pGame->pPursuit->ResetBustedAiStopState();
    g_pGame->pPursuit->DetachPlayerFromPursuit(true);
    selector.MarkDispatched();

    const bool dispatched = existingPursuit
        ? g_pGame->pPursuit->JoinExistingPursuitTarget(playerVehicle, playerSimable, *requested, now)
        : g_pGame->pPursuit->RequestJoin(playerVehicle, playerSimable, *requested);
    if (!dispatched)
    {
        copManager.ClearPursuitRequestVehicleIf(playerVehicle);
        g_pGame->pPursuit->GetMutablePursuit().GetPendingVehicle().Exchange(nullptr);
        g_pGame->pPursuit->DetachPlayerFromPursuit();
        selector.CancelSwitch();
        RestorePreviousPursuitTarget(playerVehicle, playerSimable, previousTarget, policeRace);
        g_pGame->pPlatform->LogMessage("police-player target switch dispatch failed");
        return;
    }

    g_pGame->pUI->pHUD->ClearTargetStatus();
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
        m_targets.GetTargetCount() = 0;
        m_targets.GetFocusTarget() = nullptr;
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
                !racer.IsAvailablePursuitTarget() && !racer.IsBusted() && !g_pGame->pRace->GetRace().IsArrestedOpponent(
                    race.GetParameters(),
                    simable
                )) || g_pGame->pRace->GetRace().IsFinishedOpponent(race.GetParameters(), simable))
        {
            continue;
        }
        auto& target = refreshed[refreshedCount++];
        target.vehicle = CVehicle(vehicle.GetNativeObject());
        target.worldGeneration = worldGeneration;
        target.worldVehicle = g_pGame->pWorld->TrackVehicle(vehicle);
        target.source = EPursuitTargetSource::Race;
        const auto* previous = GetPreviousTarget(simable, target.vehicle.GetNativeVehicle(), worldGeneration);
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

    m_targets.ReplaceTargets(refreshed, refreshedCount);

    if (!FindMutableTarget(m_targets.GetFocusTarget()))
    {
        if (m_targets.GetFocusTarget())
        {
            g_pGame->pPlatform->LogMessage("focus racer left the pursuit; selecting another");
        }
        m_targets.GetFocusTarget() = nullptr;
        float nearest = std::numeric_limits<float>::max();
        for (int i = 0; i < m_targets.GetTargetCount(); ++i)
        {
            if (m_targets.GetTargets()[i].distanceToPlayerSquared < nearest)
            {
                nearest = m_targets.GetTargets()[i].distanceToPlayerSquared;
                m_targets.GetFocusTarget() = m_targets.GetTargets()[i].vehicle.GetNativeSimable();
            }
        }
        if (m_targets.GetFocusTarget())
        {
            g_pGame->pPlatform->LogMessage("selected stable AI racer as HUD pursuit focus");
        }
    }
}

native::ISimable* TargetingComponent::SelectStableRacer(native::IVehicle* playerVehicle)
{
    if (FindMutableTarget(m_targets.GetFocusTarget()))
    {
        return m_targets.GetFocusTarget();
    }
    RefreshPursuitTargets(playerVehicle, g_pGame->pPlayer->GetSimable().GetNativeObject());
    return m_targets.GetFocusTarget();
}

bool TargetingComponent::IsTargetPresentInWorld(const PursuitTargetContext& target)
{
    const auto vehicle = g_pGame->pWorld->ResolveVehicle(target.worldVehicle);
    return vehicle.IsValid() && vehicle.IsActive() && !vehicle.IsDestroyed() &&
           vehicle.GetNativeObject() == target.vehicle.GetNativeVehicle() &&
           vehicle.GetSimable().GetNativeObject() == target.vehicle.GetNativeSimable();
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
            if (refreshed[j].vehicle.GetNativeSimable() == simable)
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
        const auto* previous = GetPreviousTarget(simable, vehicle.GetNativeObject(), worldGeneration);
        const bool retainedArrest = previous && previous->arrestedInFreeRoam;
        if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed() || vehicle.IsPoliceVehicle() || (
                !retainedArrest && !CanPursueVehicle(vehicle.GetNativeObject())))
        {
            continue;
        }
        auto& target = refreshed[refreshedCount];
        target.vehicle = CVehicle(vehicle.GetNativeObject());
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
        const float speed = target.vehicle.GetAbsoluteSpeed();
        if (!target.arrestedInFreeRoam && std::isfinite(speed) && speed >= g_pGame->pPlatform->GetConfiguration().
            m_fSpeedLimit)
        {
            target.speedingSince = sameFreeRoamTarget && previous->speedingSince != 0 ? previous->speedingSince : now;
            target.violationLastSeen = now;
            target.actionableViolation = target.stableRefreshCount >= kStableFreeRoamTargetRefreshes && now - target.
                                         speedingSince >= g_pGame->pPlatform->GetConfiguration().m_dwDetectionConfirmation;
        }
        target.raceIndex = refreshedCount;
        RefreshTargetVehicleContext(target, vehicle, playerPosition);
        ++refreshedCount;
    }

    m_targets.ReplaceTargets(refreshed, refreshedCount);
    const auto* focused = FindMutableTarget(m_targets.GetFocusTarget());
    if (!focused || focused->arrestedInFreeRoam)
    {
        m_targets.GetFocusTarget() = nullptr;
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
    const float maximumDistanceSquared = g_pGame->pPlatform->GetConfiguration().m_fDetectionRange * g_pGame->pPlatform->
                                         GetConfiguration().m_fDetectionRange;
    for (int i = 0; i < m_targets.GetTargetCount(); ++i)
    {
        auto& target = m_targets.GetTargets()[i];
        if ((raceTargetsOnly && target.source != EPursuitTargetSource::Race) || target.arrestedInFreeRoam || !
            IsCurrentWorldTarget(target) || (target.source == EPursuitTargetSource::Race && !g_pGame->pRace->
                                             DoesRacerInfoAllowTarget(target.vehicle.GetNativeSimable())))
        {
            continue;
        }
        const auto pursuitView = g_pGame->pPursuit->GetPursuit(target.pursuit);
        const bool hasOwnPursuit = pursuitView.IsValid()
            && pursuitView.GetTargetSimable() == target.vehicle.GetNativeSimable();
        const auto status = hasOwnPursuit ? pursuitView.GetPursuitStatus() : PursuitStatus::Unknown;
        if (hasOwnPursuit && cpa::nfs::IsCompletedPursuit(status, pursuitView.IsPerpBusted()))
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
        Vector3 targetPosition{};
        const bool hasTargetPosition = target.vehicle.TryGetPosition(targetPosition);
        const float distance = copPosition && hasTargetPosition
                                   ? CalculateDistanceSquared(*copPosition, targetPosition)
                                   : target.distanceToPlayerSquared;
        if (actionableViolationOnly && (distance > maximumDistanceSquared || !IsRacerDetected(target.vehicle.GetNativeVehicle())))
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

PursuitTargetContext* TargetingComponent::SelectNextPursuitTarget(bool policeRace)
{
    const int targetCount = m_targets.GetTargetCount();
    if (targetCount < kMinimumTargetsForSwitch)
    {
        return nullptr;
    }

    native::ISimable* anchor = g_pGame->pPursuit->GetMutablePursuit().GetTargetSelector().HasRequest()
        ? g_pGame->pPursuit->GetMutablePursuit().GetTargetSelector().GetRequestedTarget()
        : g_pGame->pPursuit->ReadStatus().IsActive() ? g_pGame->pPursuit->ReadStatus().activeTarget
                                                     : m_targets.GetFocusTarget();
    int anchorIndex = -1;
    for (int i = 0; i < targetCount; ++i)
    {
        if (m_targets.GetTargets()[i].vehicle.GetNativeSimable() == anchor)
        {
            anchorIndex = i;
            break;
        }
    }

    for (int offset = 1; offset <= targetCount; ++offset)
    {
        const int index = (anchorIndex + offset + targetCount) % targetCount;
        auto& target = m_targets.GetTargets()[index];
        if (target.vehicle.GetNativeSimable() != anchor && IsSelectablePursuitTarget(target, policeRace))
        {
            return &target;
        }
    }
    return nullptr;
}

const PursuitTargetContext* TargetingComponent::GetPreviousTarget(
    native::ISimable* simable,
    native::IVehicle* vehicle,
    std::uint32_t worldGeneration
)
{
    auto* previous = FindMutableTarget(simable);
    return previous && previous->vehicle.GetNativeVehicle() == vehicle && previous->worldGeneration == worldGeneration && g_pGame->pWorld->
           ResolveVehicle(previous->worldVehicle).GetNativeObject() == vehicle
               ? previous
               : nullptr;
}

bool TargetingComponent::CanPursueVehicle(native::IVehicle* vehicle)
{
    return g_pGame->pVehicles->GetVehicle(vehicle).GetPerpetrator() != nullptr;
}

bool TargetingComponent::IsPoliceVehicle(native::IVehicle* vehicle, native::IVehicleAI* ai)
{
    return ai && (g_pGame->pAI->GetVehicleAI(ai).IsPoliceUnit() || g_pGame->pVehicles->IsPoliceName(
                      g_pGame->pVehicles->GetVehicle(vehicle).GetVehicleName()
                  ));
}

PoliceAssignmentContext TargetingComponent::GetAssignmentContext()
{
    return {
        *g_pGame->pWorld,
        *g_pGame->pVehicles,
        *g_pGame->pAI,
        *g_pGame->pPlayer,
        *g_pGame->pRace,
        *g_pGame->pPursuit,
        *g_pGame->pPlatform,
        *this
    };
}

void TargetingComponent::RetargetAllCops(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    native::ISimable* racer
)
{
    m_assignments.RetargetAllCops(GetAssignmentContext(), playerVehicle, playerSimable, racer);
}

void TargetingComponent::ObserveRaceCopAssignments()
{
    m_assignments.ObserveRaceCopAssignments(GetAssignmentContext());
}

void TargetingComponent::ResetRaceCopAssignments()
{
    m_assignments.ResetRaceCopAssignments();
}
} // namespace cpa::runtime
