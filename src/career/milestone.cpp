#include "career/milestone.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/audio_objects.hpp"
#include "platform/mw05/milestone_menu.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::MilestoneMenu;

bool GMilestoneView::IsValid() const
{
    return GameMemory::IsReadable(m_object, Profile::MilestoneSize);
}

unsigned GMilestoneView::GetOpponentBin() const
{
    // 5DDA70 compares the record's WORD at +0A with the requested rival.
    return IsValid() ? game::GetField<std::uint16_t>(m_object, Profile::MilestoneBin) : 0u;
}

std::uint32_t GMilestoneView::GetEventKey() const
{
    if (!IsValid() || !GameMemory::MatchesCode(Profile::MilestoneEvent, Profile::MilestoneEventSignature))
    {
        return 0u;
    }
    // 5E5640: ECX=GMilestone, no stack arguments, result in EAX (ret).
    using GetEvent = std::uint32_t(CPA_THISCALL*)(NativeType*);
    return GameMemory::GetRebasedFunction<GetEvent>(Profile::MilestoneEvent)(m_object);
}
} // namespace cpa::nfs
