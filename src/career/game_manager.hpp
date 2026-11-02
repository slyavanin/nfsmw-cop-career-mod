#pragma once
#include "platform/sdk.hpp"
#include "career/milestone.hpp"

namespace cpa::nfs
{
// Partial view of the native career manager: milestones and event relocation.
// Resolve for each menu operation; never retain records across world loading.
class GManagerView final
{
public:
    static GManagerView Get();
    unsigned GetMilestoneCount() const;
    GMilestoneView GetMilestone(unsigned index) const;
    bool GetEventMapLocation(std::uint32_t event, float (&position)[2], std::uint32_t& district) const;

    std::uint32_t GetBountyEvent(unsigned index) const;
    bool RelocateToEvent(std::uint32_t event, bool startPursuit) const;
    bool PrepareFreeRoamFromSafehouse(std::uint32_t event) const;

private:
    native::GManager* m_career = nullptr;
};
} // namespace cpa::nfs
