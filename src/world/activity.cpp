#include "world/activity.hpp"

#include <cstring>
#include "platform/game_memory.hpp"
#include "platform/mw05/activity.hpp"
#include "platform/mw05/addresses.hpp"

namespace cpa::nfs
{
namespace
{
template <std::size_t Size>
bool Matches(std::uintptr_t address, const std::uint8_t (&signature)[Size])
{
    const auto* code = reinterpret_cast<const void*>(address);
    return GameMemory::IsExecutableAddress(code) && GameMemory::IsReadable(code, Size) && std::memcmp(
               code,
               signature,
               Size
           ) == 0;
}

game::GActivity* Resolve(std::uint32_t key)
{
    const auto address = GameMemory::Rebase(game::address::function::ResolveGameplayActivity);
    auto** manager = reinterpret_cast<void**>(GameMemory::Rebase(game::address::global::CareerManager));
    if (!key || !GameMemory::IsReadable(manager) || !*manager || !Matches(address, game::activity::ResolveSignature))
    {
        return nullptr;
    }
    auto* activity = reinterpret_cast<game::activity::Resolve>(address)(&key);
    return GameMemory::IsReadable(activity, game::activity::MinimumReadableSize) ? activity : nullptr;
}
} // namespace

GActivityView::GActivityView(std::uint32_t activityKey) :
    m_activityKey(activityKey)
{
}

std::uint32_t GActivityView::GetKey() const
{
    return m_activityKey;
}

bool GActivityView::IsValid() const
{
    return Resolve(m_activityKey) != nullptr;
}

bool GActivityView::NotifyRacePlacement(NFSPluginSDK::MW05::ISimable* racer, int placement) const
{
    const auto address = GameMemory::Rebase(game::address::function::NotifyRacePlacement);
    if (placement < 1 || !GameMemory::IsReadable(racer, 12u) || !Matches(
            address,
            game::activity::NotifyRacePlacementSignature
        ))
    {
        return false;
    }
    auto* activity = Resolve(m_activityKey);
    if (!activity)
    {
        return false;
    }
    // 60AA00 -> 6044C0 -> 654AF0: 28-byte message, payload at +10/+14/+18.
    reinterpret_cast<game::activity::NotifyRacePlacement>(address)(activity, racer, placement);
    return true;
}

bool GActivityView::NotifyFinished() const
{
    const auto address = GameMemory::Rebase(game::address::function::NotifyActivityFinished);
    if (!Matches(address, game::activity::NotifyFinishedSignature))
    {
        return false;
    }
    auto* activity = Resolve(m_activityKey);
    if (!activity)
    {
        return false;
    }
    // 605420 -> 604820 -> 654AF0: 20-byte message, activity handle at +10.
    reinterpret_cast<game::activity::NotifyFinished>(address)(activity);
    return true;
}
} // namespace cpa::nfs
