#include "world/vehicle_list.hpp"

#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"

#include <algorithm>

namespace cpa::nfs
{
VehicleList VehicleList::Capture()
{
    VehicleList result;
    if (!GameMemory::GetImageBase())
    {
        return result;
    }
    // Verified against SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
    // 0x40B5C0 selects bucket 0x92CD18 + index * 0x60; All is index 0.
    // 0x41D2CD/0x41D2D0 read data at +4 and count at +0xC.
    // 0x410A78 iterates IVehicle entries (IsActive +0x88, GetPosition +0xC).
    const auto* list = reinterpret_cast<const std::uint8_t*>(GameMemory::Rebase(
        game::address::global::ActiveVehicleList
    ));
    if (!GameMemory::IsReadable(list, game::layout::ActiveVehicleListSize))
    {
        return result;
    }
    const int count = game::GetField<const int>(list, game::layout::ActiveVehicleListCount);
    auto** items = game::GetField<native::IVehicle** const>(list, game::layout::ActiveVehicleListData);
    if (count < 0 || count > static_cast<int>(Capacity) || (count && !GameMemory::IsReadable(
                                                                items,
                                                                count * sizeof(*items)
                                                            )))
    {
        return result;
    }
    if (count)
    {
        std::copy_n(items, count, result.m_vehicles.begin());
    }
    result.m_count = count;
    result.m_valid = true;
    return result;
}

native::IVehicle* VehicleList::GetIdentity(int index) const
{
    return index >= 0 && index < m_count ? m_vehicles[index] : nullptr;
}

IVehicleView VehicleList::GetVehicle(int index) const
{
    return IVehicleView(GetIdentity(index));
}

IVehicleView VehicleList::Find(native::IVehicle* identity) const
{
    for (int index = 0; identity && index < m_count; ++index)
    {
        if (m_vehicles[index] == identity)
        {
            return IVehicleView(m_vehicles[index]);
        }
    }
    return {};
}
} // namespace cpa::nfs
