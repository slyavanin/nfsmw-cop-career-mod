#pragma once
#include "platform/sdk.hpp"
#include "world/world_vehicle_ref.hpp"
#include "world/world_lifecycle.hpp"
#include <NFSMODSDK/Game.MW05/World/VehicleList.h>

namespace cpa
{
// Adapter to native identities; never owns or deletes native vehicles.
class WorldVehicleRegistry final
{
public:
    WorldVehicleRef Track(const nfs::IVehicle& vehicle, const WorldLifecycle& world) const;
    nfs::IVehicle Resolve(WorldVehicleRef reference, const WorldLifecycle& world) const;
};
} // namespace cpa
