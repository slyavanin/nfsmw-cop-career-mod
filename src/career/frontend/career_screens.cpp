#include "ui/feng/frontend_screen.hpp"
#include "career/frontend/career_screens.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/AudioObjects.h>
#include <NFSMODSDK/Game.MW05/Abi/MilestoneMenu.h>

namespace cpa::nfs
{
using Profile = mw05::abi::MilestoneMenu;

bool BountyOptionView::IsValid() const
{
    return GameMemory::IsReadable(m_object, Profile::OptionExtent);
}

bool BountyOptionView::IsLocked() const
{
    return !IsValid() || mw05::GetField<std::uint8_t>(m_object, Profile::OptionLocked);
}

unsigned BountyOptionView::GetEventIndex() const
{
    return mw05::GetField<unsigned>(m_object, Profile::OptionEventIndex);
}

BountyOptionView BountyScreenView::GetSelectedOption() const
{
    return BountyOptionView(mw05::GetField<native::BountyOption*>(m_object, Profile::Selected));
}

const char* BountyScreenView::GetPackageName() const
{
    return FrontendScreenView(reinterpret_cast<native::FrontendScreen*>(m_object)).GetPackageName();
}

void ReputationOverviewView::SetChallengeEligibility(bool eligible) const
{
    mw05::GetField<std::uint8_t>(m_object, Profile::OverviewEligible) = eligible ? 1u : 0u;
    mw05::GetField<std::uint8_t>(m_object, Profile::OverviewPending) = 0u;
}

const char* ReputationOverviewView::GetPackageName() const
{
    return FrontendScreenView(reinterpret_cast<native::FrontendScreen*>(m_object)).GetPackageName();
}
} // namespace cpa::nfs
