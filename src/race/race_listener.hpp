#pragma once

#include <cstdint>

namespace cpa
{
struct PoliceRaceResultEvent
{
    bool victory = false;
    int arrested = 0;
    int escaped = 0;
    int opponents = 0;
    std::uint32_t totalExperience = 0;
};

struct IRaceListener
{
    virtual ~IRaceListener() = default;
    // New racing interval, including restarts that reuse the same native event.
    virtual void OnRaceIntervalStarted()
    {
    }

    // Objective and rewards are recorded; native race flow remains with the
    // owner. Runs synchronously before PhotoFinish can stop HUD updates.
    virtual void OnPoliceRaceResult(const PoliceRaceResultEvent&)
    {
    }
};
} // namespace cpa
