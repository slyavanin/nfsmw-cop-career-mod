#include "world/world_system.hpp"
#include <NFSMODSDK/Game.MW05/Race/RaceStatus.h>
#include "platform/sdk.hpp"

namespace cpa
{
void CWorldSystem::Refresh()
{
    const auto status = GameMemory::GetImageBase() ? nfs::GRaceStatus::Get() : nfs::GRaceStatus{};
    Update(status.IsValid(), status.IsLoading(), status.IsDrivingSessionActive());
}

void CWorldSystem::Update(bool statusValid, bool loading, bool driving)
{
    const auto previousGeneration = GetGeneration();
    m_lifecycle.Update(statusValid, loading, driving);
    if (previousGeneration != GetGeneration())
    {
        m_population.Reset();
        const auto generation = GetGeneration();
        m_listeners.NotifyListeners(
            [&](IWorldListener& listener)
            {
                listener.OnWorldGenerationChanged(previousGeneration, generation);
            }
        );
    }
}

nfs::VehicleList CWorldSystem::GetVehicles() const
{
    return HasWorld() ? nfs::VehicleList::Capture() : nfs::VehicleList{};
}

WorldVehicleRef CWorldSystem::TrackVehicle(const nfs::IVehicle& vehicle) const
{
    return m_vehicles.Track(vehicle, m_lifecycle);
}

nfs::IVehicle CWorldSystem::ResolveVehicle(WorldVehicleRef reference) const
{
    return m_vehicles.Resolve(reference, m_lifecycle);
}
} // namespace cpa
