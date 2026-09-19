#include "race/race_system.hpp"
#include "nfs/enums/race_status_enums.hpp"

namespace cpa::runtime
{
bool CRaceSystem::UsesStandardRacerRules() const
{
    const auto race = GetStatus();
    // Keep native rules through countdown and results, even after the race
    // timer stops. Freeroam can retain the outgoing race parameters.
    return !race.IsFreeroam() && race.GetRaceType() == static_cast<int>(nfs::RaceType::Drag);
}

bool CRaceSystem::UpdateDragRace(
    native::IVehicle*, native::ISimable*, DWORD, int
)
{
    // Drag is currently a native racer event, including for police profiles.
    m_race.Reset();
    return false;
}
} // namespace cpa::runtime
