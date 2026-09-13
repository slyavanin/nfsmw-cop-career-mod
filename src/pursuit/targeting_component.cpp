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

bool TargetingComponent::IsRacerDetected(native::IVehicle* playerVehicle, const PursuitTargetContext& target)
{
    const auto player = g_pGame->pVehicles->GetVehicle(playerVehicle);
    const auto racer = g_pGame->pVehicles->GetVehicle(target.vehicle);
    const Vector3* playerPosition = player.GetPosition();
    const Vector3* targetPosition = racer.GetPosition();
    if (!playerPosition || !targetPosition)
    {
        return false;
    }

    // Target contexts are refreshed on the retarget interval, but pursuit
    // perception is sampled every frame.  Never reject a newly selected
    // visible target using the previous refresh's cached distance.
    const float distanceSquared = DistanceSquared(*playerPosition, *targetPosition);
    const float maximumDistanceSquared = g_pGame->pPlatform->Configuration().m_fDetectionRange * g_pGame->pPlatform->
                                         Configuration().m_fDetectionRange;
    if (distanceSquared > maximumDistanceSquared)
    {
        return false;
    }
    if (distanceSquared <= kCloseRangeDetectionMeters * kCloseRangeDetectionMeters)
    {
        return true;
    }

    Vector3 heading{};
    if (!player.ComputeHeading(heading))
    {
        return false;
    }
    const float dx = targetPosition->x - playerPosition->x;
    const float dz = targetPosition->z - playerPosition->z;
    const float horizontalDistanceSquared = dx * dx + dz * dz;
    if (horizontalDistanceSquared < numeric::MinimumHeadingLengthSquared)
    {
        return true;
    }
    const float inverseDistance = 1.0f / std::sqrt(horizontalDistanceSquared);
    const float directionDot = heading.x * dx * inverseDistance + heading.z * dz * inverseDistance;
    return directionDot >= g_pGame->pPlatform->Configuration().m_fDetectionFOVCosine;
}

void TargetingComponent::UpdatePlayerPursuitObservation(native::IVehicle* playerVehicle, DWORD now)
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
    pursuitAi.canSeeTarget = pursuitAi.inPursuit && target && IsRacerDetected(playerVehicle, *target);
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
