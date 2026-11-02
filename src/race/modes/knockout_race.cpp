#include "platform/sdk.hpp"
#include "race/race_system.hpp"

namespace cpa::runtime
{
bool CRaceSystem::UpdateKnockoutRace(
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

void CRaceSystem::ResolveLastKnockoutRacer(native::ISimable* playerSimable)
{
    const auto race = GetStatus();
    if (!race.IsRaceTimerRunning() || !race.FindRacer(playerSimable).IsValid())
    {
        return;
    }

    native::ISimable* survivor = nullptr;
    bool hasKnockedOutOpponent = false;
    for (int index = 0; index < race.GetRacerCount(); ++index)
    {
        const auto racer = race.GetRacer(index);
        if (!racer.IsValid())
        {
            return;
        }
        native::ISimable* simable = racer.GetSimable();
        if (simable == playerSimable)
        {
            continue;
        }
        // Use actual knockout flags, not a guessed/custom race-type enum.
        // A race with only one opponent must not finish at its start.
        hasKnockedOutOpponent |= racer.IsKnockedOut();
        if (racer.IsEliminated() || IsResolvedRaceOpponent(simable))
        {
            continue;
        }
        if (!simable || survivor)
        {
            return;
        }
        survivor = simable;
    }
    if (!hasKnockedOutOpponent || !survivor)
    {
        return;
    }

    // PlayerCar remains immune to knockout, but is not a racing opponent.
    // Publish through the police finish adapter: the original script
    // would still count PlayerCar and wait for another elimination.
    OnNotifyRaceFinished(survivor);
}
} // namespace cpa::runtime
