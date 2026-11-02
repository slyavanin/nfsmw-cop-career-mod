#include "world/road_navigation_view.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Abi/SoundAI.h>

namespace cpa::nfs
{
bool RoadNavigationView::ReadStreetSpeechId(int& street) const
{
    using Profile = mw05::abi::SoundAI;
    if (!GameMemory::IsReadable(m_object, Profile::NavigationExtent) || !GameMemory::MatchesCode(
            Profile::StreetSpeechId,
            Profile::StreetSpeechIdSignature
        ))
    {
        return false;
    }
    const auto value = GameMemory::GetRebasedFunction<int(NFSMOD_THISCALL *)(native::RoadNavigation*)>(
        Profile::StreetSpeechId
    )(m_object);
    if (value <= 0 || value >= static_cast<int>(Profile::FirstInvalidStreet))
    {
        return false;
    }
    street = value;
    return true;
}
} // namespace cpa::nfs
