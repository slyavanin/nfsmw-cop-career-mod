#include "platform/sdk.hpp"
#include "race/finished_race_vehicles.hpp"
#include "world/world_system.hpp"
#include <NFSMODSDK/Game.MW05/Constants.h>

namespace cpa::runtime
{
void FinishedRaceVehicles::Reset()
{
    m_entries = {};
}

void FinishedRaceVehicles::ReleaseForRace(
    const nfs::GRaceStatusView& race,
    CWorldSystem& world,
    hooks::VehicleForceStopOffFn releaseStop
)
{
    for (auto& entry : m_entries)
    {
        const auto vehicle = world.ResolveVehicle(entry.reference);
        if (vehicle.IsValid() && race.ContainsRacer(vehicle.GetSimable().GetNativeObject()))
        {
            entry = {};
            if (releaseStop)
            {
                releaseStop(vehicle.GetNativeObject(), mw05::vehicle_stop::ForceStop);
            }
        }
    }
}

void FinishedRaceVehicles::Update(CWorldSystem& world, DWORD now, void (*log)(const char*))
{
    for (auto& entry : m_entries)
    {
        const auto vehicle = world.ResolveVehicle(entry.reference);
        if (!vehicle.IsValid())
        {
            entry = {};
            continue;
        }
        if (entry.despawnRequested)
        {
            continue;
        }
        if (now - entry.finishedAt >= kFinishedVehicleDespawnDelayMs && vehicle.GetSimable().RequestDespawn())
        {
            entry.despawnRequested = true;
            log("finished racer queued for native despawn after 30 seconds");
            continue;
        }
        vehicle.ForceStopOn(mw05::vehicle_stop::ForceStop);
    }
}

bool FinishedRaceVehicles::Contains(native::IVehicle* vehicle, const CWorldSystem& world) const
{
    if (!vehicle)
    {
        return false;
    }
    for (const auto& entry : m_entries)
    {
        if (world.ResolveVehicle(entry.reference).GetNativeObject() == vehicle)
        {
            return true;
        }
    }
    return false;
}

void FinishedRaceVehicles::Stop(const nfs::ISimableView& simable, CWorldSystem& world, DWORD now)
{
    const auto vehicle = simable.GetVehicle();
    if (!vehicle.IsValid())
    {
        return;
    }
    for (auto& entry : m_entries)
    {
        if (world.ResolveVehicle(entry.reference).GetSimable().GetNativeObject() == simable.GetNativeObject())
        {
            return;
        }
        if (!world.ResolveVehicle(entry.reference).IsValid())
        {
            const auto reference = world.TrackVehicle(vehicle);
            if (!reference.handle)
            {
                return;
            }
            entry = {reference, now, false};
            vehicle.ForceStopOn(mw05::vehicle_stop::ForceStop);
            return;
        }
    }
}
} // namespace cpa::runtime
