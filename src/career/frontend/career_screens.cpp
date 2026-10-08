#include "frontend/frontend_screen.hpp"
#include "career/frontend/career_screens.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/audio_objects.hpp"
#include "platform/mw05/milestone_menu.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::MilestoneMenu;

bool BountyOptionView::IsValid() const
{
    return GameMemory::IsReadable(m_object, Profile::OptionExtent);
}

bool BountyOptionView::IsLocked() const
{
    return !IsValid() || game::GetField<std::uint8_t>(m_object, Profile::OptionLocked);
}

unsigned BountyOptionView::GetEventIndex() const
{
    return game::GetField<unsigned>(m_object, Profile::OptionEventIndex);
}

BountyOptionView BountyScreenView::GetSelectedOption() const
{
    return BountyOptionView(game::GetField<native::BountyOption*>(m_object, Profile::Selected));
}

const char* BountyScreenView::GetPackageName() const
{
    return FrontendScreenView(reinterpret_cast<native::FrontendScreen*>(m_object)).GetPackageName();
}

void ReputationOverviewView::SetChallengeEligibility(bool eligible) const
{
    game::GetField<std::uint8_t>(m_object, Profile::OverviewEligible) = eligible ? 1u : 0u;
    game::GetField<std::uint8_t>(m_object, Profile::OverviewPending) = 0u;
}

const char* ReputationOverviewView::GetPackageName() const
{
    return FrontendScreenView(reinterpret_cast<native::FrontendScreen*>(m_object)).GetPackageName();
}
} // namespace cpa::nfs
