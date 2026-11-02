#include "career/milestone.hpp"

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/AudioObjects.h>
#include <NFSMODSDK/Game.MW05/Abi/MilestoneMenu.h>

namespace cpa::nfs
{
using Profile = mw05::abi::MilestoneMenu;

bool GMilestoneView::IsValid() const
{
    return GameMemory::IsReadable(m_object, Profile::MilestoneSize);
}

unsigned GMilestoneView::GetOpponentBin() const
{
    // 5DDA70 compares the record's WORD at +0A with the requested rival.
    return IsValid() ? mw05::GetField<std::uint16_t>(m_object, Profile::MilestoneBin) : 0u;
}

std::uint32_t GMilestoneView::GetEventKey() const
{
    if (!IsValid() || !GameMemory::MatchesCode(Profile::MilestoneEvent, Profile::MilestoneEventSignature))
    {
        return 0u;
    }
    // 5E5640: ECX=GMilestone, no stack arguments, result in EAX (ret).
    using GetEvent = std::uint32_t(NFSMOD_THISCALL*)(NativeType*);
    return GameMemory::GetRebasedFunction<GetEvent>(Profile::MilestoneEvent)(m_object);
}
} // namespace cpa::nfs
