#pragma once
#include "core/listeners.hpp"
#include "world/world_listener.hpp"
#include "world/world_lifecycle.hpp"
#include "world/world_vehicle_registry.hpp"
#include "world/vehicle_population.hpp"

namespace cpa
{
class CWorldSystem final
{
public:
    void AddListener(IWorldListener* listener)
    {
        m_listeners.AddListener(listener);
    }

    void RemoveListener(IWorldListener* listener)
    {
        m_listeners.RemoveListener(listener);
    }

    void Refresh();
    void Update(bool statusValid, bool loading, bool driving);

    bool IsLoading() const
    {
        return m_lifecycle.IsLoading();
    }

    bool IsAvailable() const
    {
        return m_lifecycle.CanDrive();
    }

    bool HasWorld() const
    {
        return m_lifecycle.HasWorld();
    }

    std::uint32_t GetGeneration() const
    {
        return m_lifecycle.GetGeneration();
    }

    bool IsCurrentGeneration(std::uint32_t value) const
    {
        return m_lifecycle.IsCurrentGeneration(value);
    }

    nfs::VehicleList GetVehicles() const;
    WorldVehicleRef TrackVehicle(const nfs::IVehicleView& vehicle) const;
    nfs::IVehicleView ResolveVehicle(WorldVehicleRef reference) const;

    VehiclePopulation& GetPopulation()
    {
        return m_population;
    }

private:
    Listeners<IWorldListener> m_listeners;
    WorldLifecycle m_lifecycle;
    WorldVehicleRegistry m_vehicles;
    VehiclePopulation m_population;
};
} // namespace cpa
