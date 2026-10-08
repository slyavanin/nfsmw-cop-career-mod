#include "race/racer_catchup.hpp"
#include "platform/mw05/racer_catchup.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "game/game.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace cpa::nfs
{
namespace
{
using Profile = game::mw05::RacerCatchup;
// Installed PE32 SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// These are interface-relative fields, not an assumed complete AIPerpVehicle
// layout. GetSkill adds [IVehicleAI+760] to base skill [IVehicleAI+75C];
// GetShortcutSkill adds [IVehicleAI+76C] to that same base. GetCatchupCheat
// consumes the same skill pair through ICheater+40/+3C. All return in ST(0),
// take only ECX and end with RET (409379/409381, 433429/433431, 4093DC/4093F8).
using GetRating = float(CPA_THISCALL*)(void*);

float CalculateWithoutCatchup(void* nativeInterface, std::uintptr_t address, std::size_t correctionOffset)
{
    const auto original = reinterpret_cast<GetRating>(GameMemory::Rebase(address));
    if (!g_pGame->pPursuit->ArePoliceRuntimeHooksActive() || !g_pGame->pRace->IsPoliceArrestRaceActive() || !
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
    return CalculateWithoutCatchup(ai, Profile::GetSkill, Profile::AiGlueSkill);
}

float CPA_THISCALL GetShortcutSkill(void* ai)
{
    return CalculateWithoutCatchup(ai, Profile::GetShortcutSkill, Profile::AiGlueOutput);
}

float CPA_THISCALL GetCatchupCheat(void* cheater)
{
    return CalculateWithoutCatchup(cheater, Profile::GetCatchupCheat, Profile::CheaterGlueSkill);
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
        const std::uint8_t (&bytes)[13];
    } signatures[] = {
        {Profile::GetSkill, Profile::GetSkillSignature},
        {Profile::GetShortcutSkill, Profile::GetShortcutSkillSignature},
        {Profile::GetCatchupCheat, Profile::GetCatchupCheatSignature},
    };
    const struct
    {
        std::uintptr_t address;
        std::uintptr_t original;
        GetRating replacement;
    } slots[] = {
        {Profile::RacerSkillSlot, Profile::GetSkill, &GetSkill},
        {Profile::TrafficRacerSkillSlot, Profile::GetSkill, &GetSkill},
        {Profile::RacerShortcutSkillSlot, Profile::GetShortcutSkill, &GetShortcutSkill},
        {Profile::TrafficRacerShortcutSkillSlot, Profile::GetShortcutSkill, &GetShortcutSkill},
        {Profile::RacerCatchupSlot, Profile::GetCatchupCheat, &GetCatchupCheat},
        {Profile::TrafficRacerCatchupSlot, Profile::GetCatchupCheat, &GetCatchupCheat},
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
