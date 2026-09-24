#pragma once

#include <cstdint>

namespace cpa::career
{
struct PoliceCareerProgressEvent
{
    std::uint32_t identity = 0;
    std::uint32_t generation = 0;
    std::uint32_t experience = 0;
    std::uint8_t serviceBin = 0;
    std::uint8_t completedMilestones = 0;
    bool persisted = false;
};

// Gameplay/frontend-thread progress notifications, outside profile locks.
// State can be live even when saving failed; persisted makes that explicit.
struct IPoliceCareerListener
{
    virtual ~IPoliceCareerListener() = default;
    virtual void OnPoliceCareerProgressChanged(const PoliceCareerProgressEvent& event) = 0;
};
} // namespace cpa::career
