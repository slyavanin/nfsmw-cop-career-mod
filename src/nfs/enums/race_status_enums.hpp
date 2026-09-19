#pragma once

#include <cstdint>

namespace cpa::nfs
{
// GRace::Type, shared with cFrontEndDatabase::RaceType.
enum class RaceType : int
{
    None = -1,
    Sprint = 0,
    Circuit = 1,
    Drag = 2,
    Knockout = 3,
    Tollbooth = 4,
    Speedtrap = 5,
    Checkpoint = 6,
    CashGrab = 7,
    Challenge = 8,
    JumpToSpeedtrap = 9,
    JumpToMilestone = 10
};

enum class RaceContext : int
{
    Unknown = -1,
    QuickRace = 0,
    Online = 1,
    Career = 2
};

enum ERacePlayMode
{
    eRPM_Freeroam = 0, eRPM_Racing = 1, eRPM_Unknown = -1
};
} // namespace cpa::nfs
