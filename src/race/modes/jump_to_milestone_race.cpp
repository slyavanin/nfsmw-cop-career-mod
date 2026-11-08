#include "platform/sdk.hpp"
#include "race/race_system.hpp"

namespace cpa::runtime
{
bool CRaceSystem::UpdateJumpToMilestoneRace(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    DWORD now,
    int raceMode
)
{
    return UpdateRaceArrestObjective(playerVehicle, playerSimable, now, raceMode);
}
} // namespace cpa::runtime
