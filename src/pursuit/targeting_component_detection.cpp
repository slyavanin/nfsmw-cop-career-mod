#include "pursuit/targeting_component.hpp"
#include "career/frontend/police_milestones.hpp"
#include "game/game.hpp"
#include "platform/mw05/types.hpp"

#include "audio/sound_system.hpp"
#include "core/core_constants.hpp"
#include "core/numeric_constants.hpp"
#include "platform/platform_constants.hpp"
#include "platform/game_memory.hpp"
#include "game/game_hooks.hpp"
#include "game/police_hook_state.hpp"
#include "ui/hud/hud_system.hpp"
#include "pursuit/cop_manager.hpp"
#include "pursuit/pursuit.hpp"
#include "vehicle/vehicle.hpp"
#include "pursuit/pursuit_constants.hpp"
#include "pursuit/pursuit_system.hpp"
#include "pursuit/pursuit_target.hpp"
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
using nfs::IPursuitView;
using nfs::IVehicleAIView;
using nfs::IVehicleView;

using namespace cpa::hooks;

void TargetingComponent::UpdateSpeedingRacerDetection(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    DWORD now
)
{
    auto& detection = m_targets.GetDetection();
    const bool pursuitKeyPressed = g_pGame->pPursuit->ConsumeStartPursuitRequest();

    const auto race = g_pGame->pRace->GetStatus();
    // Restart recreates targets before the countdown ends. Consume the action
    // request above, but discard candidates and accepted requests until GO.
    const bool raceWaitingForStart = race.GetPlayMode() == nfs::eRPM_Racing && !race.IsRaceTimerRunning();
    if (g_pGame->pSound->IsGameAudioPaused() || raceWaitingForStart)
    {
        detection.ClearObservations();
        g_pGame->pPursuit->SelectCandidate(nullptr);
        return;
    }

    if (career::UpdateMilestonePursuit(playerVehicle, playerSimable, now))
    {
        return;
    }

    if (g_pGame->pPursuit->ReadStatus().HasJoinFailed())
    {
        if (static_cast<LONG>(g_pGame->pPursuit->GetMutablePursuit().GetJoinFailureUntil() - now) > 0)
        {
            return;
        }
        g_pGame->pPursuit->ResetParticipation();
        g_pGame->pPursuit->GetMutablePursuit().GetJoinFailureUntil() = 0;
    }

    if (g_pGame->pPursuit->ReadStatus().IsJoining() || g_pGame->pPursuit->ReadStatus().IsActive()
        || g_pGame->pPursuit->GetRegisteredPursuit().IsValid())
    {
        detection.ClearObservations();
        return;
    }

    if (detection.GetAcceptedOffender())
    {
        auto* accepted = FindMutableTarget(detection.GetAcceptedOffender());
        if (!accepted || accepted->worldGeneration != detection.GetAcceptedWorldGeneration()
            || accepted->arrestedInFreeRoam || !IsCurrentWorldTarget(*accepted)
            || accepted->vehicle.GetAbsoluteSpeed()
                < g_pGame->pPlatform->GetConfiguration().m_fSpeedLimit
            || !IsRacerVisibleToPlayer(accepted->vehicle.GetNativeVehicle()))
        {
            g_pGame->pPlatform->LogMessage("accepted speeding offender is no longer eligible");
            detection.ClearObservations();
            g_pGame->pPursuit->SelectCandidate(nullptr);
        }
        else if (
            static_cast<LONG>(detection.GetNextRequestTime() - now) <= 0
            && g_pGame->pPursuit->RequestJoin(playerVehicle, playerSimable, *accepted))
        {
            m_targets.GetFocusTarget() = accepted->vehicle.GetNativeSimable();
            g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().canSeeTarget = true;
            g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().targetSeenAt = now;
            detection.SetNextRequestTime(now + g_pGame->pPlatform->GetConfiguration().m_dwPursuitRequestCooldown);
            detection.ClearObservations();

            const int speedKph = static_cast<int>(
                accepted->vehicle.GetAbsoluteSpeed() *
                kKilometersPerHourPerMeterPerSecond + numeric::PositiveIntegerRoundingBias);
            const int distanceMeters = static_cast<int>(
                std::sqrt(accepted->distanceToPlayerSquared) + numeric::PositiveIntegerRoundingBias);
            static constexpr std::size_t kLineCapacity = 224;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "H accepted; native police pursuit dispatched: " "target=%p race=%ld speed=%ld km/h distance=%ld m "
                "unit=%p",
                accepted->vehicle.GetNativeSimable(),
                accepted->raceIndex + 1,
                speedKph,
                distanceMeters,
                playerVehicle
            );
            g_pGame->pPlatform->LogMessage(line);
        }
        return;
    }

    PursuitTargetContext* best = nullptr;
    auto* tracked = FindMutableTarget(detection.GetCandidate());
    if (tracked && tracked->worldGeneration == detection.GetCandidateWorldGeneration()
        && !tracked->arrestedInFreeRoam && IsCurrentWorldTarget(*tracked)
        && tracked->vehicle.GetAbsoluteSpeed()
            >= g_pGame->pPlatform->GetConfiguration().m_fSpeedLimit
        && IsRacerVisibleToPlayer(tracked->vehicle.GetNativeVehicle()))
    {
        // Do not switch between two nearby racers every refresh. Once a
        // violation is confirmed, retain that offender while it remains
        // observable; another racer is selected only after this one is lost.
        best = tracked;
    }
    else
    {
        float bestDistanceSquared = std::numeric_limits<float>::max();
        for (int i = 0; i < m_targets.GetTargetCount(); ++i)
        {
            auto& target = m_targets.GetTargets()[i];
            // The player may join an already active native pursuit. Only
            // reject the exact target already owned by this PlayerCar
            // session.
            const auto pursuit = g_pGame->pPursuit->GetRegisteredPursuit();
            const bool alreadyRegisteredTarget = pursuit.IsValid()
                && pursuit.GetTargetSimable() == target.vehicle.GetNativeSimable();
            if (alreadyRegisteredTarget || target.arrestedInFreeRoam || !IsCurrentWorldTarget(target)
                || target.vehicle.GetAbsoluteSpeed() < g_pGame->pPlatform->GetConfiguration().m_fSpeedLimit
                || !IsRacerVisibleToPlayer(target.vehicle.GetNativeVehicle()))
            {
                continue;
            }
            if (target.distanceToPlayerSquared < bestDistanceSquared)
            {
                best = &target;
                bestDistanceSquared = target.distanceToPlayerSquared;
            }
        }
    }

    if (!best)
    {
        // Losing personal contact removes the invitation and restarts confirmation.
        detection.ClearCandidate();
        g_pGame->pPursuit->SelectCandidate(nullptr);
        return;
    }
    if (detection.GetCandidate() != best->vehicle.GetNativeSimable())
    {
        detection.SelectCandidate(best->vehicle.GetNativeSimable(), best->worldGeneration, now);
        g_pGame->pPursuit->SelectCandidate(best->vehicle.GetNativeSimable(), best->worldGeneration);
        return;
    }
    if (now - detection.GetCandidateSince()
        < g_pGame->pPlatform->GetConfiguration().m_dwDetectionConfirmation)
    {
        return;
    }

    // Keep the action target stable while the prompt is visible. This also
    // makes multiple racers deterministic: H always selects the nearest
    // confirmed violation currently visible to the police.
    m_targets.GetFocusTarget() = best->vehicle.GetNativeSimable();
    if (pursuitKeyPressed && static_cast<LONG>(detection.GetNextRequestTime() - now) <= 0)
    {
        detection.AcceptOffender(best->vehicle.GetNativeSimable(), best->worldGeneration);
        g_pGame->pPlatform->LogMessage("H pressed for speeding offender");
    }
}

const PursuitTargetContext* TargetingComponent::FindPursuitTarget(
    native::ISimable* simable) const
{
    return m_targets.FindTarget(simable);
}

PursuitTargetContext* TargetingComponent::FindMutableTarget(
    native::ISimable* simable)
{
    return m_targets.FindTarget(simable);
}

native::IPursuit* TargetingComponent::ResolveExistingPursuitForTarget(PursuitTargetContext& offender)
{
    native::IPursuit* livePursuit = g_pGame->pPlatform->pMemory->IsReadable(offender.vehicleAi)
                                        ? g_pGame->pAI->GetVehicleAI(offender.vehicleAi).GetPursuit().GetNativeObject()
                                        : nullptr;
    native::IPursuit* candidates[]{livePursuit, offender.pursuit};
    for (native::IPursuit* pursuit : candidates)
    {
        const auto pursuitView = g_pGame->pPursuit->GetPursuit(pursuit);
        if (!pursuitView.IsValid()
            || pursuitView.GetTargetSimable() != offender.vehicle.GetNativeSimable()
            || cpa::nfs::IsCompletedPursuit(pursuitView.GetPursuitStatus(), pursuitView.IsPerpBusted()))
        {
            continue;
        }
        offender.pursuit = pursuit;
        return pursuit;
    }
    return nullptr;
}

} // namespace cpa::runtime
