#include "race/race_system.hpp"

namespace cpa::runtime
{
bool CRaceSystem::UpdateDragRace(
    native::IVehicle*, native::ISimable*, DWORD, int
)
{
    // Drag is currently a native racer event, including for police profiles.
    m_race.Reset();
    return false;
}
} // namespace cpa::runtime
