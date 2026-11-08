#include "platform/sdk.hpp"
#include "race/race_system.hpp"
#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/Race/RaceStatusEnums.h>

namespace cpa::runtime
{
PoliceObjectiveSettings CRaceSystem::GetCurrentObjective() const
{
    const auto race = GetStatus();
    return g_pGame->pPlatform->GetConfiguration().m_objectives.GetForRace(
        race.GetRaceType(),
        race.GetBlacklistOpponentBin() != 0
    );
}

bool CRaceSystem::UsesStandardRacerRules() const
{
    return !GetStatus().IsFreeroam() && GetCurrentObjective().nativeRules;
}

bool CRaceSystem::UpdatePoliceRaceObjective(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now)
{
    if (UsesStandardRacerRules())
    {
        m_race.Reset();
        return false;
    }
    if (!IsPoliceArrestRaceActive())
    {
        // Keep key-edge observation and controller reset active outside races.
        return UpdateRaceArrestObjective(playerVehicle, playerSimable, now, -1);
    }
    const int nativeMode = GetCurrentRaceType();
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
