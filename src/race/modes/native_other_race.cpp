#include "platform/sdk.hpp"
#include "race/race_system.hpp"

namespace cpa::runtime
{
// Custom events retain the flag-based knockout fallback.
bool CRaceSystem::UpdateNativeOtherRace(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    DWORD now,
    int raceMode
)
{
    if (IsPoliceArrestRaceActive() && !GetStatus().GetBlacklistOpponentBin())
    {
        ResolveLastKnockoutRacer(playerSimable);
    }
    return UpdateRaceArrestObjective(playerVehicle, playerSimable, now, raceMode);
}
} // namespace cpa::runtime
