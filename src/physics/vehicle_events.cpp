#include "physics/vehicle_events.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Abi/PoliceRadioObservers.h>

namespace cpa::nfs
{
using Profile = mw05::abi::PoliceRadioObservers;

bool CollisionEventView::ReadParticipants(std::uint32_t& first, std::uint32_t& second) const
{
    if (!GameMemory::IsReadable(m_event, 0x50))
    {
        return false;
    }
    first = mw05::GetField<std::uint32_t>(m_event, Profile::CollisionFirstSimable);
    second = mw05::GetField<std::uint32_t>(m_event, Profile::CollisionSecondSimable);
    return true;
}

bool TireDamageEventView::ReadSimableHandle(std::uint32_t& handle) const
{
    if (!GameMemory::IsReadable(m_event, Profile::TireEventSimable + sizeof(handle)))
    {
        return false;
    }
    handle = mw05::GetField<std::uint32_t>(m_event, Profile::TireEventSimable);
    return true;
}
} // namespace cpa::nfs
