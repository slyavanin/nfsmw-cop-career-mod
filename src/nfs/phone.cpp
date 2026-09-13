#include "nfs/phone.hpp"

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/addresses.hpp"

namespace cpa::nfs
{
namespace
{
using QueueFn = void(CPA_THISCALL*)(void*, unsigned);
void* ResolveContext()
{
    auto** slot = reinterpret_cast<void**>(GameMemory::Rebase(game::address::global::SmsContext));
    return GameMemory::IsReadable(slot) ? *slot : nullptr;
}
}

bool Phone::AddMessageSource(MessageSource source, void* owner)
{
    return m_sources.Add(source, owner);
}

void Phone::SetOriginalMessageLookup(const void* lookup)
{
    m_originalLookup = lookup;
}

PhoneMessage* Phone::FindMessage(void* nativeCareer, unsigned id) const
{
    PhoneMessage* message = nullptr;
    if (m_sources.Resolve(id, message)) { return message; }
    using Lookup = PhoneMessage*(CPA_THISCALL*)(void*, unsigned);
    const auto* original = m_originalLookup.load();
    const auto address = original ? original :
        reinterpret_cast<const void*>(GameMemory::Rebase(game::address::function::GetSmsMessage));
    if (!GameMemory::IsExecutableAddress(address)) { return nullptr; }
    // During hook installation the patched entry may already redirect here,
    // while its trampoline has not been published yet. Never recurse into it.
    if (!original && (!GameMemory::IsReadable(address, 1) ||
        *static_cast<const std::uint8_t*>(address) == 0xE9u)) { return nullptr; }
    return reinterpret_cast<Lookup>(const_cast<void*>(address))(nativeCareer, id);
}

bool Phone::CanQueueMessage() const
{
    const auto queue = GameMemory::RebasedFunction<QueueFn>(game::address::function::QueueSmsMessage);
    return ResolveContext() && GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(queue));
}

bool Phone::QueueMessage(unsigned id) const
{
    auto* context = ResolveContext();
    const auto queue = GameMemory::RebasedFunction<QueueFn>(game::address::function::QueueSmsMessage);
    if (!context || !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(queue))) { return false; }
    // Stock queued delivery (0x6202C9). The context owns the queue and removes
    // duplicate IDs; actual delivery and inbox flags are handled by native UI.
    queue(context, id);
    return true;
}
} // namespace cpa::nfs
