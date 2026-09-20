#pragma once
#include "world/world_vehicle_ref.hpp"
#include "world/world_lifecycle.hpp"
#include "world/vehicle_list.hpp"

namespace cpa
{
// Adapter to native identities; never owns or deletes native vehicles.
class WorldVehicleRegistry final
{
public:
    WorldVehicleRef Track(const nfs::IVehicleView& vehicle, const WorldLifecycle& world) const;
    nfs::IVehicleView Resolve(WorldVehicleRef reference, const WorldLifecycle& world) const;
};
} // namespace cpa
