#pragma once

#include <cstddef>
#include <cstdint>

namespace cpa
{
struct PoliceRaceRoster
{
    int opponents = 0;
    int arrested = 0;
    int escaped = 0;
    int disabledWithoutArrest = 0;
    bool singleArrestObjective = false;
};

struct PoliceRaceUpdate
{
    bool started = false;
    bool objectiveChanged = false;
    bool finalizeVictory = false;
    bool finalizeFailure = false;
};
} // namespace cpa
