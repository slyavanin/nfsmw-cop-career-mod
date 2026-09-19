#include "race/race_system.hpp"

namespace cpa::runtime
{
bool CRaceSystem::UpdateTollboothRace(
    native::IVehicle*, native::ISimable*, DWORD, int
)
{
    // Native checkpoints and the time limit decide this solo event's result.
    m_race.Reset();
    return false;
}
} // namespace cpa::runtime
