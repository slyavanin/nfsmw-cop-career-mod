#include "world/road_navigation_view.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/sound_ai.hpp"

namespace cpa::nfs
{
bool RoadNavigationView::ReadStreetSpeechId(int& street) const
{
    using Profile = game::mw05::SoundAI;
    if (!GameMemory::IsReadable(m_object, Profile::NavigationExtent) || !GameMemory::MatchesCode(
            Profile::StreetSpeechId,
            Profile::StreetSpeechIdSignature
        ))
    {
        return false;
    }
    const auto value = GameMemory::GetRebasedFunction<int(CPA_THISCALL *)(native::RoadNavigation*)>(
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
