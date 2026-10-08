#include "world/world_system.hpp"
#include "race/race_status.hpp"
#include "platform/game_memory.hpp"

namespace cpa
{
void CWorldSystem::Refresh()
{
    const auto status = GameMemory::GetImageBase() ? nfs::GRaceStatusView::Get() : nfs::GRaceStatusView{};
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

WorldVehicleRef CWorldSystem::TrackVehicle(const nfs::IVehicleView& vehicle) const
{
    return m_vehicles.Track(vehicle, m_lifecycle);
}

nfs::IVehicleView CWorldSystem::ResolveVehicle(WorldVehicleRef reference) const
{
    return m_vehicles.Resolve(reference, m_lifecycle);
}
} // namespace cpa
