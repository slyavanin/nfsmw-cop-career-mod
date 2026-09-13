#include "world/world_vehicle_registry.hpp"

namespace cpa
{
WorldVehicleRef WorldVehicleRegistry::Track(const nfs::IVehicleView& vehicle, const WorldLifecycle& world) const
{
    if (!world.HasWorld() || !vehicle.IsValid())
    {
        return {};
    }
    const auto live = nfs::VehicleList::Capture().Find(vehicle.GetNativeObject());
    return live.IsValid() ? WorldVehicleRef{live.GetSimable().GetHandle(), world.GetGeneration()}
                          : WorldVehicleRef{};
}

nfs::IVehicleView WorldVehicleRegistry::Resolve(WorldVehicleRef reference, const WorldLifecycle& world) const
{
    if (!reference.handle || !world.IsCurrentGeneration(reference.generation))
    {
        return {};
    }
    const auto vehicles = nfs::VehicleList::Capture();
    for (int index = 0; index < vehicles.GetCount(); ++index)
    {
        const auto vehicle = vehicles.GetVehicle(index);
        if (vehicle.IsValid() && vehicle.GetSimable().GetHandle() == reference.handle)
        {
            return vehicle;
        }
    }
    return {};
}
} // namespace cpa
