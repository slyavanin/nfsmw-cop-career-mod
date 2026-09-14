#include "nfs/racer_catchup.hpp"

#include "core/calling_conventions.hpp"
#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "game/game.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace cpa::nfs
{
namespace
{
// Installed PE32 SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// These are interface-relative fields, not an assumed complete AIPerpVehicle
// layout. GetSkill adds [IVehicleAI+760] to base skill [IVehicleAI+75C];
// GetShortcutSkill adds [IVehicleAI+76C] to that same base. GetCatchupCheat
// consumes the same skill pair through ICheater+40/+3C. All return in ST(0),
// take only ECX and end with RET (409379/409381, 433429/433431, 4093DC/4093F8).
constexpr std::uintptr_t kGetSkill = 0x00409340u;
constexpr std::uintptr_t kGetShortcutSkill = 0x004333F0u;
constexpr std::uintptr_t kGetCatchupCheat = 0x00409390u;
constexpr std::size_t kAiGlueSkill = 0x760;
constexpr std::size_t kAiGlueOutput = 0x76C;
constexpr std::size_t kCheaterGlueSkill = 0x40;
using GetRating = float(CPA_THISCALL*)(void*);

float WithoutCatchup(void* nativeInterface, std::uintptr_t address, std::size_t correctionOffset)
{
    const auto original = reinterpret_cast<GetRating>(GameMemory::Rebase(address));
    if (!g_pGame->pPursuit->PoliceRuntimeHooksActive() || !g_pGame->pRace->PoliceArrestRaceActive() || !
        GameMemory::IsReadable(nativeInterface, correctionOffset + sizeof(float)))
    {
        return original(nativeInterface);
    }

    // Preserve native base difficulty and interpolation. Suppress only the
    // additive glue input for this synchronous getter, then restore its bits.
    // This neither changes the roster nor persists changes in race settings.
    auto* correction = static_cast<std::uint8_t*>(nativeInterface) + correctionOffset;
    std::uint32_t saved = 0;
    std::memcpy(&saved, correction, sizeof(saved));
    const float neutral = 0.0f;
    std::memcpy(correction, &neutral, sizeof(neutral));
    const float result = original(nativeInterface);
    std::memcpy(correction, &saved, sizeof(saved));
    return result;
}

float CPA_THISCALL GetSkill(void* ai)
{
    return WithoutCatchup(ai, kGetSkill, kAiGlueSkill);
}

float CPA_THISCALL GetShortcutSkill(void* ai)
{
    return WithoutCatchup(ai, kGetShortcutSkill, kAiGlueOutput);
}

float CPA_THISCALL GetCatchupCheat(void* cheater)
{
    return WithoutCatchup(cheater, kGetCatchupCheat, kCheaterGlueSkill);
}
}

bool RacerCatchup::Install()
{
    static bool installed = false;
    if (installed)
    {
        return true;
    }
    const struct
    {
        std::uintptr_t address;
        std::uint8_t bytes[13];
    } signatures[] = {
        {kGetSkill, {0x51, 0xD9, 0x81, 0x60, 0x07, 0, 0, 0xD8, 0x81, 0x5C, 0x07, 0, 0}},
        {kGetShortcutSkill, {0x51, 0xD9, 0x81, 0x6C, 0x07, 0, 0, 0xD8, 0x81, 0x5C, 0x07, 0, 0}},
        {kGetCatchupCheat, {0x51, 0xD9, 0x41, 0x40, 0xD8, 0x41, 0x3C, 0xD8, 0x25, 0x6C, 0x09, 0x89, 0}},
    };
    const struct
    {
        std::uintptr_t address;
        std::uintptr_t original;
        GetRating replacement;
    } slots[] = {
        {0x00892384u, kGetSkill, &GetSkill},
        {0x0089270Cu, kGetSkill, &GetSkill},
        {0x00892388u, kGetShortcutSkill, &GetShortcutSkill},
        {0x00892710u, kGetShortcutSkill, &GetShortcutSkill},
        {0x00892240u, kGetCatchupCheat, &GetCatchupCheat},
        {0x008925C8u, kGetCatchupCheat, &GetCatchupCheat},
    };
    // Validate every consumer before changing any slot. PlayerCar's separate
    // AIVehicleHuman tables and methods are deliberately outside this patch.
    for (const auto& signature : signatures)
    {
        const auto* code = reinterpret_cast<const void*>(GameMemory::Rebase(signature.address));
        if (!GameMemory::IsExecutableAddress(code) || !GameMemory::IsReadable(code, sizeof(signature.bytes)) ||
            std::memcmp(code, signature.bytes, sizeof(signature.bytes)) != 0)
        {
            return false;
        }
    }
    for (const auto& slot : slots)
    {
        const auto* entry = reinterpret_cast<const std::uintptr_t*>(GameMemory::Rebase(slot.address));
        if (!GameMemory::IsReadable(entry, sizeof(*entry)) || *entry != GameMemory::Rebase(slot.original))
        {
            return false;
        }
    }
    for (const auto& slot : slots)
    {
        const auto original = GameMemory::Rebase(slot.original);
        const auto replacement = reinterpret_cast<std::uintptr_t>(slot.replacement);
        if (!CodePatcher::Patch(
            slot.address,
            reinterpret_cast<const std::uint8_t*>(&original),
            reinterpret_cast<const std::uint8_t*>(&replacement),
            sizeof(replacement),
            false
        ))
        {
            return false;
        }
    }
    installed = true;
    return true;
}
}
