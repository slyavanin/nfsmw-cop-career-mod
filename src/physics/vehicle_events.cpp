#include "physics/vehicle_events.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/police_radio_observers.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::PoliceRadioObservers;

bool CollisionEventView::ReadParticipants(std::uint32_t& first, std::uint32_t& second) const
{
    if (!GameMemory::IsReadable(m_event, 0x50))
    {
        return false;
    }
    first = game::GetField<std::uint32_t>(m_event, Profile::CollisionFirstSimable);
    second = game::GetField<std::uint32_t>(m_event, Profile::CollisionSecondSimable);
    return true;
}

bool TireDamageEventView::ReadSimableHandle(std::uint32_t& handle) const
{
    if (!GameMemory::IsReadable(m_event, Profile::TireEventSimable + sizeof(handle)))
    {
        return false;
    }
    handle = game::GetField<std::uint32_t>(m_event, Profile::TireEventSimable);
    return true;
}
} // namespace cpa::nfs
