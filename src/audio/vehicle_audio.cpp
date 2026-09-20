#include "audio/vehicle_audio.hpp"

#include "platform/game_memory.hpp"
#include "platform/mw05/addresses.hpp"

namespace cpa::nfs
{
ActiveVehicleAudioList ActiveVehicleAudioList::Get()
{
    ActiveVehicleAudioList result;
    auto* listSlot = reinterpret_cast<game::ActiveVehicleAudioComponent***>(GameMemory::Rebase(
        game::address::global::ActiveVehicleAudioComponents
    ));
    auto* countSlot = reinterpret_cast<const int*>(GameMemory::Rebase(
        game::address::global::ActiveVehicleAudioComponentCount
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

game::ActiveVehicleAudioComponent* ActiveVehicleAudioList::GetComponent(int index) const
{
    if (index < 0 || index >= m_count)
    {
        return nullptr;
    }
    auto* component = m_data[index];
    return GameMemory::IsReadable(component, game::ActiveVehicleAudioComponent::MinimumReadableSize)
               ? component
               : nullptr;
}
} // namespace cpa::nfs
