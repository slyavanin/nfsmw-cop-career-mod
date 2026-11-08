#pragma once
#include "platform/sdk.hpp"

#include "world/world_vehicle_ref.hpp"
#include "race/race_constants.hpp"
#include <NFSMODSDK/Game.MW05/Race/RaceStatus.h>
#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>
#include "game/game_hooks.hpp"

#include <array>

namespace cpa
{
class CWorldSystem;
}

namespace cpa::runtime
{
// Owns retained stops and despawn requests, identified by world generation/handle.
class FinishedRaceVehicles final
{
public:
    void Reset();
    void ReleaseForRace(
        const nfs::GRaceStatus& race,
        CWorldSystem& world,
        hooks::VehicleForceStopOffFn releaseStop
    );
    void Stop(const nfs::ISimable& simable, CWorldSystem& world, DWORD now);
    void Update(CWorldSystem& world, DWORD now, void (*log)(const char*));
    bool Contains(native::IVehicle* vehicle, const CWorldSystem& world) const;

private:
    struct Entry
    {
        WorldVehicleRef reference;
        DWORD finishedAt = 0;
        bool despawnRequested = false;
    };

    std::array<Entry, kMaxRaceEntries> m_entries{};
};
} // namespace cpa::runtime
