#include "nfs/vehicle_perception.hpp"
#include "core/constants/numeric_constants.hpp"
#include <cmath>

namespace cpa::nfs
{
bool VehiclePerception::CanObserve(const IVehicleView& player, const IVehicleView& racer,
                                   float range, float closeRange, float fieldOfViewCosine)
{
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
    const float maximumDistanceSquared = range * range;
    if (distanceSquared > maximumDistanceSquared)
    {
        return false;
    }
    if (distanceSquared <= closeRange * closeRange)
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
    return directionDot >= fieldOfViewCosine;
}
}
