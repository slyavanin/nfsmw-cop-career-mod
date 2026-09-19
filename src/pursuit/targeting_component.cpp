#include "pursuit/targeting_component.hpp"
#include "game/game.hpp"
#include "nfs/mw05/types.hpp"

#include "audio/sound_system.hpp"
#include "core/code_patch.hpp"
#include "core/constants/numeric_constants.hpp"
#include "core/constants/platform_constants.hpp"
#include "core/logger.hpp"
#include "core/vector3.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/hud_system.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/constants/pursuit_constants.hpp"
#include "pursuit/pursuit_system.hpp"
#include "pursuit/types/pursuit_target.hpp"
#include "race/race_system.hpp"
#include "runtime/types/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace cpa::runtime
{
using PursuitTargetContext = PursuitTarget;
using nfs::ISimableView;
using nfs::IVehicleView;

using namespace cpa::hooks;

bool TargetingComponent::IsRacerDetected(native::IVehicle* vehicle)
{
    const auto racer = g_pGame->pVehicles->GetVehicle(vehicle);
    if (!racer.IsValid() || !racer.IsActive() || racer.IsDestroyed())
    {
        return false;
    }
    for (int i = 0; i < g_pGame->pPursuit->Pursuit().TargetCount(); ++i)
    {
        const auto& target = g_pGame->pPursuit->Pursuit().GetTargets()[i];
        if (target.vehicle == vehicle && target.arrestedInFreeRoam && g_pGame->pWorld->ResolveVehicle(
                target.worldVehicle
            ).GetNativeObject() == vehicle)
        {
            return false;
        }
    }
    // Passing the racer must not turn clear rearward contact into an escape.
    // Like the minimap, use unobstructed sight regardless of vehicle heading.
    const auto player = g_pGame->pVehicles->GetVehicle(g_pGame->pPlayer->PolicePlayer().GetVehicle());
    if (player.IsValid() && player.IsActive() && !player.IsDestroyed() && g_pGame->pPhysics->HasDirectViewOf(
            player,
            racer
        ))
    {
        return true;
    }

    const auto vehicles = g_pGame->pWorld->GetVehicles();
    for (int i = 0; i < vehicles.GetCount(); ++i)
    {
        const auto cop = vehicles.GetVehicle(i);
        if (!cop.IsValid() || cop.GetNativeObject() == vehicle || cop.GetNativeObject() == player.GetNativeObject() || !
            cop.IsPoliceVehicle() || !cop.IsActive() || cop.IsDestroyed())
        {
            continue;
        }
        if (g_pGame->pPhysics->HasDirectViewOf(cop, racer))
        {
            return true;
        }
    }
    return false;
}

bool TargetingComponent::IsRacerVisibleToPlayer(native::IVehicle* vehicle)
{
    const auto racer = g_pGame->pVehicles->GetVehicle(vehicle);
    const auto player = g_pGame->pVehicles->GetVehicle(g_pGame->pPlayer->PolicePlayer().GetVehicle());
    if (!racer.IsValid() || !racer.IsActive() || racer.IsDestroyed() || !player.IsValid() || !player.IsActive() ||
        player.IsDestroyed())
    {
        return false;
    }

    const auto* playerPosition = player.GetPosition();
    const auto* racerPosition = racer.GetPosition();
    const float range = g_pGame->pPlatform->Configuration().m_fDetectionRange;
    if (!playerPosition || !racerPosition || !std::isfinite(range) || range <= 0.0f)
    {
        return false;
    }
    const float distanceSquared = DistanceSquared(*playerPosition, *racerPosition);
    // Invitations require nearby personal contact, including rearward sight.
    // Use the same world collision query as pursuit and minimap detection.
    return std::isfinite(distanceSquared) && distanceSquared <= range * range && g_pGame->pPhysics->HasDirectViewOf(
               player,
               racer
           );
}

void TargetingComponent::UpdatePlayerPursuitObservation(DWORD now)
{
    auto& pursuitAi = g_pGame->pPlayer->PolicePlayer().GetPursuitAI();
    native::ISimable* observedTarget = g_pGame->pPlayer->Session().IsActive()
                                           ? g_pGame->pPlayer->Session().activeTarget
                                           : g_pGame->pPursuit->Pursuit().FocusTarget();
    auto* target = FindPursuitTarget(observedTarget);
    PursuitTargetContext directTarget{};
    if (!target && observedTarget)
    {
        directTarget.simable = observedTarget;
        directTarget.vehicle = g_pGame->pVehicles->GetSimable(observedTarget).GetVehicle().GetNativeObject();
        target = directTarget.vehicle ? &directTarget : nullptr;
    }
    // Other police units publish their own observations to the native pursuit.
    pursuitAi.canSeeTarget = pursuitAi.inPursuit && target && IsRacerVisibleToPlayer(target->vehicle);
    if (pursuitAi.canSeeTarget)
    {
        pursuitAi.targetSeenAt = now;
    }
    g_pGame->pPursuit->SynchronizePlayerPursuitSight();
}

bool TargetingComponent::IsUsableRacer(native::ISimable* wantedSimable)
{
    if (!wantedSimable || !g_pGame->pRace->RacerInfoAllowsTarget(wantedSimable))
    {
        return false;
    }
    const IVehicleView vehicle = g_pGame->pVehicles->GetSimable(wantedSimable).GetVehicle();
    return vehicle.IsValid() && vehicle.IsActive() && !vehicle.IsDestroyed();
}
} // namespace cpa::runtime
