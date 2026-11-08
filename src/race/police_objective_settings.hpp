#pragma once
#include "platform/sdk.hpp"

#include <algorithm>
#include <array>
#include <NFSMODSDK/Game.MW05/Race/RaceStatusEnums.h>

namespace cpa
{
struct PoliceObjectiveSettings
{
    bool nativeRules = false;
    // Zero means all opponents; positive values are capped to the roster size.
    int requiredArrests = 0;

    int GetRequiredArrestCount(int opponents) const
    {
        return requiredArrests > 0 ? std::min(requiredArrests, opponents) : opponents;
    }
};

struct PoliceObjectivesSettings
{
    std::array<PoliceObjectiveSettings, 11> modes = []
    {
        std::array<PoliceObjectiveSettings, 11> values{};
        values[static_cast<int>(nfs::RaceType::Sprint)].requiredArrests = 1;
        values[static_cast<int>(nfs::RaceType::Drag)].nativeRules = true;
        values[static_cast<int>(nfs::RaceType::Tollbooth)].nativeRules = true;
        return values;
    }();
    PoliceObjectiveSettings boss;
    PoliceObjectiveSettings other;

    const PoliceObjectiveSettings& GetForRace(int mode, bool blacklistOpponent) const
    {
        if (blacklistOpponent)
        {
            return boss;
        }
        return mode >= 0 && static_cast<std::size_t>(mode) < modes.size() ? modes[mode] : other;
    }
};
} // namespace cpa
