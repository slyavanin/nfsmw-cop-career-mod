#pragma once

#include "nfs/mw05/addresses.hpp"

#include <cstdint>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"

namespace cpa::nfs
{
// Shared native language lookup. The phone hook supplies its original trampoline
// so native-label clients do not reject our own patched entry point.
class CGameLanguage final
{
public:
    static void SetOriginalLookup(const void* original)
    {
        s_originalLookup = original;
    }

    static const char* FindNativeText(std::uint32_t hash)
    {
        const auto* count = reinterpret_cast<const unsigned*>(GameMemory::Rebase(
            game::address::global::LanguageStringCount
        ));
        if (!GameMemory::IsReadable(count, sizeof(*count)) || !*count)
        {
            return nullptr;
        }
        const void* address = s_originalLookup
                                  ? s_originalLookup
                                  : reinterpret_cast<const void*>(GameMemory::Rebase(
                                      game::address::function::GetLocalizedString
                                  ));
        constexpr std::uint8_t signature[] = {0x53, 0x8B, 0x1D, 0x80, 0xCF, 0x91, 0x00};
        if (!GameMemory::IsExecutableAddress(address) || !GameMemory::IsReadable(address, sizeof(signature)) ||
            std::memcmp(address, signature, sizeof(signature)) != 0)
        {
            return nullptr;
        }
        // Hash in EDX, unused ECX, char* result in EAX. The trampoline copies
        // complete original instructions, then resumes after the patched entry.
        using Lookup = const char*(CPA_FASTCALL*)(void*, std::uint32_t);
        const char* text = reinterpret_cast<Lookup>(const_cast<void*>(address))(nullptr, hash);
        return GameMemory::IsReadable(text, 1u) && *text ? text : nullptr;
    }

private:
    inline static const void* s_originalLookup = nullptr;
};
} // namespace cpa::nfs
