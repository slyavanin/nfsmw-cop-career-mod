#include "pursuit/targeting_component.hpp"

#include "audio/audio_component.hpp"
#include "core/code_patch.hpp"
#include "core/constants/numeric_constants.hpp"
#include "core/constants/platform_constants.hpp"
#include "core/logger.hpp"
#include "core/vector3.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/hud_component.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/constants/pursuit_constants.hpp"
#include "pursuit/pursuit_component.hpp"
#include "pursuit/types/pursuit_target.hpp"
#include "race/race_component.hpp"
#include "runtime/types/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace cpa::runtime {

using PursuitTargetContext = cpa::PursuitTarget;
using cpa::nfs::ISimableView;
using cpa::nfs::IVehicleView;

using namespace cpa::hooks;

TargetingComponent::TargetingComponent(
        void (*log)(const char*),
        const SPoliceConfiguration& config,
        const SPoliceHookState& hooks,
        AudioComponent& audio,
        HudComponent& hud,
        PursuitComponent& pursuit,
        RaceComponent& race)
    : m_log(log),
      m_config(config),
      m_hooks(hooks),
      m_audioComponent(audio),
      m_hudComponent(hud),
      m_pursuitComponent(pursuit),
      m_raceComponent(race) {}

bool TargetingComponent::IsUsableRacer(void* wantedSimable) {
    if (!wantedSimable || !m_raceComponent.RacerInfoAllowsTarget(wantedSimable)) return false;
    const IVehicleView vehicle =
        ISimableView(wantedSimable).GetVehicle();
    return vehicle.IsValid() &&
        vehicle.IsActive() &&
        !vehicle.IsDestroyed();
}

float TargetingComponent::DistanceSquared(const Vector3& a, const Vector3& b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    const float dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}

bool TargetingComponent::IsRacerDetected(
        void* playerVehicle, const PursuitTargetContext& target) {
    const IVehicleView player(playerVehicle);
    const IVehicleView racer(target.vehicle);
    const Vector3* playerPosition = player.GetPosition();
    const Vector3* targetPosition = racer.GetPosition();
    if (!playerPosition || !targetPosition) {
        return false;
    }

    // Target contexts are refreshed on the retarget interval, but pursuit
    // perception is sampled every frame.  Never reject a newly selected
    // visible target using the previous refresh's cached distance.
    const float distanceSquared =
        DistanceSquared(*playerPosition, *targetPosition);
    const float maximumDistanceSquared =
        m_config.m_fDetectionRange * m_config.m_fDetectionRange;
    if (distanceSquared > maximumDistanceSquared) {
        return false;
    }
    if (distanceSquared <=
        kCloseRangeDetectionMeters * kCloseRangeDetectionMeters) {
        return true;
    }

    Vector3 heading{};
    if (!player.ComputeHeading(heading)) {
        return false;
    }
    const float dx = targetPosition->x - playerPosition->x;
    const float dz = targetPosition->z - playerPosition->z;
    const float horizontalDistanceSquared = dx * dx + dz * dz;
    if (horizontalDistanceSquared < cpa::numeric::MinimumHeadingLengthSquared) return true;
    const float inverseDistance =
        1.0f / std::sqrt(horizontalDistanceSquared);
    const float directionDot =
        heading.x * dx * inverseDistance +
        heading.z * dz * inverseDistance;
    return directionDot >= m_config.m_fDetectionFOVCosine;
}

void TargetingComponent::UpdatePlayerPursuitObservation(
        void* playerVehicle, DWORD now) {
    auto& pursuitAi = m_pursuitComponent.Player().GetPursuitAI();
    void* observedTarget =
        m_pursuitComponent.Pursuit().GetSession().IsActive()
            ? m_pursuitComponent.Pursuit().GetSession().activeTarget
            : m_pursuitComponent.Pursuit().FocusTarget();
    auto* target = FindPursuitTarget(observedTarget);
    PursuitTargetContext directTarget{};
    if (!target && observedTarget) {
        directTarget.simable = observedTarget;
        directTarget.vehicle =
            ISimableView(observedTarget).
                GetVehicle().GetNativeObject();
        target = directTarget.vehicle
            ? &directTarget
            : nullptr;
    }
    pursuitAi.canSeeTarget =
        pursuitAi.inPursuit &&
        target &&
        IsRacerDetected(playerVehicle, *target);
    if (pursuitAi.canSeeTarget) {
        pursuitAi.targetSeenAt = now;
    }
    m_pursuitComponent.SynchronizePlayerPursuitSight();
}

}  // namespace cpa::runtime
