#include "race/race_system.hpp"
#include "nfs/enums/race_status_enums.hpp"

namespace cpa::runtime
{
bool CRaceSystem::UsesStandardRacerRules() const
{
    const auto race = GetStatus();
    // Keep native rules through countdown and results, even after the race
    // timer stops. Freeroam can retain the outgoing race parameters.
    const auto mode = static_cast<nfs::RaceType>(race.GetRaceType());
    return !race.IsFreeroam() && (mode == nfs::RaceType::Drag || mode == nfs::RaceType::Tollbooth);
}

bool CRaceSystem::UpdatePoliceRaceObjective(
    native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now
)
{
    if (UsesStandardRacerRules())
    {
        if (CurrentRaceType() == static_cast<int>(nfs::RaceType::Tollbooth))
        {
            return UpdateTollboothRace(playerVehicle, playerSimable, now, static_cast<int>(nfs::RaceType::Tollbooth));
        }
        return UpdateDragRace(playerVehicle, playerSimable, now, static_cast<int>(nfs::RaceType::Drag));
    }
    if (!PoliceArrestRaceActive())
    {
        // Keep key-edge observation and controller reset active outside races.
        return UpdateRaceArrestObjective(playerVehicle, playerSimable, now, -1);
    }
    const int nativeMode = CurrentRaceType();
    const int mode = nativeMode >= 0 ? nativeMode : static_cast<int>(PoliceRaceMode::NativeOther);
    switch (static_cast<nfs::RaceType>(mode))
    {
    case nfs::RaceType::Sprint:
        return UpdateSprintRace(playerVehicle, playerSimable, now, mode);
    case nfs::RaceType::Circuit:
        return UpdateCircuitRace(playerVehicle, playerSimable, now, mode);
    case nfs::RaceType::Drag:
        return UpdateDragRace(playerVehicle, playerSimable, now, mode);
    case nfs::RaceType::Knockout:
        return UpdateKnockoutRace(playerVehicle, playerSimable, now, mode);
    case nfs::RaceType::Tollbooth:
        return UpdateTollboothRace(playerVehicle, playerSimable, now, mode);
    case nfs::RaceType::Speedtrap:
        return UpdateSpeedtrapRace(playerVehicle, playerSimable, now, mode);
    case nfs::RaceType::Checkpoint:
        return UpdateCheckpointRace(playerVehicle, playerSimable, now, mode);
    case nfs::RaceType::CashGrab:
        return UpdateCashGrabRace(playerVehicle, playerSimable, now, mode);
    case nfs::RaceType::Challenge:
        return UpdateChallengeRace(playerVehicle, playerSimable, now, mode);
    case nfs::RaceType::JumpToSpeedtrap:
        return UpdateJumpToSpeedtrapRace(playerVehicle, playerSimable, now, mode);
    case nfs::RaceType::JumpToMilestone:
        return UpdateJumpToMilestoneRace(playerVehicle, playerSimable, now, mode);
    default:
        return UpdateNativeOtherRace(playerVehicle, playerSimable, now, mode);
    }
}
} // namespace cpa::runtime
