#pragma once

#include <cstdint>

namespace cpa::nfs
{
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
