#pragma once
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>

namespace cpa::nfs
{
// Geometric observation using current vehicle positions and heading. This does
// not test occlusion or decide whether a vehicle is a suspect. Views are borrowed
// for this call; the application supplies its range and field-of-view policy.
class VehiclePerception final
{
public:
    static bool CanObserve(
        const IVehicle& observer,
        const IVehicle& target,
        float range,
        float closeRange,
        float fieldOfViewCosine
    );
};
}
