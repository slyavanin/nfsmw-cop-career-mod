#include "nfs/speech_objects.hpp"
#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/mw05/executable_profile.hpp"
namespace cpa::nfs
{
native::IActivity* SoundAIView::GetActivity() const
{
    if (!IsValid())
    {
        return nullptr;
    }
    return reinterpret_cast<native::IActivity*>(
    static_cast<std::uint8_t*>(m_object) + game::layout::SoundAiActivityInterface);
}

SoundAIView SoundAIView::FromActivity(
native::IActivity* activity)
{
    if (!IsSupportedActivity(activity))
    {
        return SoundAIView{};
    }
    auto* primary = reinterpret_cast<std::uint8_t*>(activity) - game::layout::SoundAiActivityInterface;
    return SoundAIView(primary);
}

bool SoundAIView::IsSupportedActivity(
native::IActivity* activity)
{
    if (!GameMemory::IsReadable(activity))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(activity);
    if (
    table != reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::SoundAiActivity)) ||
    !GameMemory::IsReadable(table + game::slot::ActivityDetach, sizeof(void*)))
    {
        return false;
    }
    return table[game::slot::ActivityAttach] ==
           reinterpret_cast<void*>(GameMemory::Rebase(game::address::function::SoundAiActivityAttach)) &&
           table[game::slot::ActivityDetach] ==
           reinterpret_cast<void*>(GameMemory::Rebase(game::address::function::SoundAiActivityDetach)) &&
           GameMemory::IsExecutableAddress(table[game::slot::ActivityAttach]) &&
           GameMemory::IsExecutableAddress(table[game::slot::ActivityDetach]);
}

bool SoundAIView::IsValid() const

{
    if (!GameMemory::IsReadable(m_object, game::layout::SoundAiObjectSize))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(m_object);
    if (table != reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::SoundAi)))
    {
        return false;
    }
    auto* activity =
    reinterpret_cast<native::IActivity*>(static_cast<std::uint8_t*>(m_object) + game::layout::SoundAiActivityInterface);
    return IsSupportedActivity(activity);
}

bool EAXCopView::IsValid() const
{
    if (!GameMemory::IsReadable(m_object, game::layout::EaxCopObjectSize))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(m_object);
    return table == reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::EaxCop)) &&
           GameMemory::IsReadable(table, game::slot::EaxCopMethodCount * sizeof(void*));
}


std::uintptr_t EAXCopView::GetMethodAddress(
std::size_t slot) const
{
    if (!IsValid() || slot >= game::slot::EaxCopMethodCount)
        return 0u;
    auto** table = *static_cast<void***>(m_object);
    return GameMemory::IsExecutableAddress(table[slot]) ? reinterpret_cast<std::uintptr_t>(table[slot]) : 0u;
}
bool EAXCopView::SetupBullhorn() const
{
    const auto function = GetMethodAddress(game::slot::EaxCopSetupBullhorn);
    if (
    function != GameMemory::Rebase(game::address::function::EaxCopSetupBullhorn) ||
    !GameMemory::MatchesCode(
    game::address::function::EaxCopSetupBullhorn, profile::kExpectedEaxCopSetupBullhornPrologue))
        return false;
    using Setup = void(CPA_THISCALL*)(void*);
    reinterpret_cast<Setup>(function)(m_object);
    return true;
}
} // namespace cpa::nfs
