#include "platform/mw05/language.hpp"
#include "ui/language/language.hpp"

#include <cstring>
#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
bool CGameLanguage::AddTextSource(TextSource source, void* owner)
{
    return m_sources.Add(source, owner);
}

const char* CGameLanguage::FindText(std::uint32_t hash, void* nativeContext) const
{
    const char* text = nullptr;
    if (m_sources.Resolve(hash, text))
    {
        return text;
    }
    const auto* original = m_originalLookup.load();
    const void* address = original
                              ? original
                              : reinterpret_cast<const void*>(GameMemory::Rebase(
                                  game::address::function::GetLocalizedString
                              ));
    if (!GameMemory::IsExecutableAddress(address))
    {
        return nullptr;
    }
    // Do not re-enter a newly patched lookup before its trampoline is published.
    if (!original && (!GameMemory::IsReadable(address, 1) || *static_cast<const std::uint8_t*>(address) == 0xE9u))
    {
        return nullptr;
    }
    using Lookup = const char*(CPA_FASTCALL*)(void*, std::uint32_t);
    return reinterpret_cast<Lookup>(const_cast<void*>(address))(nativeContext, hash);
}

const char* CGameLanguage::FindNativeText(std::uint32_t hash)
{
    const auto* count = reinterpret_cast<const unsigned*>(GameMemory::Rebase(
        game::address::global::LanguageStringCount
    ));
    if (!GameMemory::IsReadable(count, sizeof(*count)) || !*count)
    {
        return nullptr;
    }
    const auto* original = m_originalLookup.load();
    const void* address = original
                              ? original
                              : reinterpret_cast<const void*>(GameMemory::Rebase(
                                  game::address::function::GetLocalizedString
                              ));

    if (!GameMemory::IsExecutableAddress(address) || !GameMemory::IsReadable(
            address,
            sizeof(game::mw05::Language::GetLocalizedStringSignature)
        ) || std::memcmp(
            address,
            game::mw05::Language::GetLocalizedStringSignature,
            sizeof(game::mw05::Language::GetLocalizedStringSignature)
        ) != 0)
    {
        return nullptr;
    }
    // Hash in EDX, unused ECX, char* result in EAX. The trampoline copies
    // complete original instructions, then resumes after the patched entry.
    using Lookup = const char*(CPA_FASTCALL*)(void*, std::uint32_t);
    const char* text = reinterpret_cast<Lookup>(const_cast<void*>(address))(nullptr, hash);
    return GameMemory::IsReadable(text, 1u) && *text ? text : nullptr;
}

std::uint32_t CGameLanguage::HashKey(const char* name)
{
    std::uint32_t value = game::string_hash::InitialValue;
    if (!name)
    {
        return value;
    }
    while (*name)
    {
        value = value * game::string_hash::Multiplier + static_cast<unsigned char>(*name++);
    }
    return value;
}

bool CGameLanguage::IsLanguage(std::uint32_t language) const
{
    const auto* current = reinterpret_cast<const std::uint32_t*>(GameMemory::Rebase(
        game::address::global::ActiveLanguage
    ));
    return GameMemory::IsReadable(current) && *current == language;
}

bool CGameLanguage::EncodeText(const wchar_t* text, char* buffer, int capacity) const
{
    if (!text || !buffer || capacity <= game::frontend_language::TerminatorReserve)
    {
        return false;
    }
    auto** map = reinterpret_cast<void**>(GameMemory::Rebase(game::address::global::ActiveCharacterMap));
    if (!GameMemory::IsReadable(map) || !GameMemory::IsReadable(*map, game::layout::FrontendCharacterMapSize))
    {
        return false;
    }
    using Encode = bool(CPA_CDECL*)(char*, int, const wchar_t*);
    const auto encode = GameMemory::GetRebasedFunction<Encode>(game::address::function::EncodeFrontendText);
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(encode)))
    {
        return false;
    }
    return encode(buffer, capacity - game::frontend_language::TerminatorReserve, text);
}
} // namespace cpa::nfs
