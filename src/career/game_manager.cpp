#include "career/game_manager.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/audio_objects.hpp"
#include "platform/mw05/milestone_menu.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::MilestoneMenu;

GManagerView GManagerView::Get()
{
    GManagerView result;
    auto** slot = reinterpret_cast<native::GManager**>(GameMemory::Rebase(Profile::Career));
    if (GameMemory::IsReadable(slot) && GameMemory::IsReadable(*slot, Profile::CareerExtent))
    {
        result.m_career = *slot;
    }
    return result;
}

unsigned GManagerView::GetMilestoneCount() const
{
    if (!GameMemory::IsReadable(m_career, Profile::CareerExtent))
    {
        return 0u;
    }
    const auto count = game::GetField<unsigned>(m_career, Profile::MilestoneCount);
    const auto* records = game::GetField<const void*>(m_career, Profile::MilestoneRecords);
    return count && count <= 4096u && GameMemory::IsReadable(records, count * Profile::MilestoneSize) ? count : 0u;
}

GMilestoneView GManagerView::GetMilestone(unsigned index) const
{
    if (index >= GetMilestoneCount())
    {
        return GMilestoneView{};
    }
    auto* records = game::GetField<std::uint8_t*>(m_career, Profile::MilestoneRecords);
    return GMilestoneView(reinterpret_cast<native::GMilestone*>(records + index * Profile::MilestoneSize));
}

bool GManagerView::GetEventMapLocation(std::uint32_t event, float (&position)[2], std::uint32_t& district) const
{
    if (!event || !GameMemory::IsReadable(m_career, Profile::CareerExtent) || !GameMemory::MatchesCode(
            Profile::EventMapLocation,
            Profile::EventMapLocationSignature
        ))
    {
        return false;
    }
    using GetLocation = bool(CPA_THISCALL*)(void*, std::uint32_t, float*, std::uint32_t*);
    return GameMemory::GetRebasedFunction<GetLocation>(Profile::EventMapLocation)(m_career, event, position, &district);
}

std::uint32_t GManagerView::GetBountyEvent(unsigned index) const
{
    if (!GameMemory::IsReadable(m_career, Profile::CareerExtent) || !GameMemory::MatchesCode(
            Profile::BountyEvent,
            Profile::BountyEventSignature
        ))
    {
        return 0u;
    }
    using GetEvent = std::uint32_t(CPA_THISCALL*)(native::GManager*, unsigned);
    return GameMemory::GetRebasedFunction<GetEvent>(Profile::BountyEvent)(m_career, index);
}

bool GManagerView::RelocateToEvent(std::uint32_t event, bool startPursuit) const
{
    if (!event || !GameMemory::IsReadable(m_career, Profile::CareerExtent) || !GameMemory::MatchesCode(
            Profile::RelocateToEvent,
            Profile::NotifySignature
        ))
    {
        return false;
    }
    using Relocate = bool(CPA_THISCALL*)(native::GManager*, std::uint32_t, bool);
    return GameMemory::GetRebasedFunction<Relocate>(Profile::RelocateToEvent)(m_career, event, startPursuit);
}

bool GManagerView::PrepareFreeRoamFromSafehouse(std::uint32_t event) const
{
    if (!event || !GameMemory::IsReadable(m_career, Profile::CareerExtent))
    {
        return false;
    }
    game::GetField<std::uint32_t>(m_career, Profile::LaunchEvent) = event;
    game::GetField<std::uint8_t>(m_career, Profile::LaunchFromSafehouse) = 0u;
    game::GetField<std::uint32_t>(m_career, Profile::LaunchRace) = 0u;
    return true;
}
} // namespace cpa::nfs
