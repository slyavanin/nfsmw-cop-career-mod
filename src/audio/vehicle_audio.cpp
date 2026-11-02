#include "audio/vehicle_audio.hpp"

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Addresses.h>

namespace cpa::nfs
{
ActiveVehicleAudioList ActiveVehicleAudioList::Get()
{
    ActiveVehicleAudioList result;
    auto* listSlot = reinterpret_cast<mw05::ActiveVehicleAudioComponent***>(GameMemory::Rebase(
        mw05::address::global::ActiveVehicleAudioComponents
    ));
    auto* countSlot = reinterpret_cast<const int*>(GameMemory::Rebase(
        mw05::address::global::ActiveVehicleAudioComponentCount
    ));
    if (!GameMemory::IsReadable(listSlot) || !GameMemory::IsReadable(countSlot))
    {
        return result;
    }
    constexpr int maximumComponents = 128;
    const int count = *countSlot;
    auto** data = *listSlot;
    if (!data || count <= 0 || count > maximumComponents || !GameMemory::IsReadable(
            data,
            static_cast<std::size_t>(count) * sizeof(*data)
        ))
    {
        return result;
    }
    result.m_data = data;
    result.m_count = count;
    return result;
}

mw05::ActiveVehicleAudioComponent* ActiveVehicleAudioList::GetComponent(int index) const
{
    if (index < 0 || index >= m_count)
    {
        return nullptr;
    }
    auto* component = m_data[index];
    return GameMemory::IsReadable(component, mw05::ActiveVehicleAudioComponent::MinimumReadableSize)
               ? component
               : nullptr;
}
} // namespace cpa::nfs
