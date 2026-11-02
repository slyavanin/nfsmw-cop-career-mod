#pragma once
#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct RacerCatchup final
{
    static constexpr std::uint8_t GetSkillSignature[13] = {
        0x51,
        0xD9,
        0x81,
        0x60,
        0x07,
        0,
        0,
        0xD8,
        0x81,
        0x5C,
        0x07,
        0,
        0
    };
    static constexpr std::uint8_t GetShortcutSkillSignature[13] = {
        0x51,
        0xD9,
        0x81,
        0x6C,
        0x07,
        0,
        0,
        0xD8,
        0x81,
        0x5C,
        0x07,
        0,
        0
    };
    static constexpr std::uint8_t GetCatchupCheatSignature[13] = {
        0x51,
        0xD9,
        0x41,
        0x40,
        0xD8,
        0x41,
        0x3C,
        0xD8,
        0x25,
        0x6C,
        0x09,
        0x89,
        0
    };

    static constexpr std::uintptr_t GetSkill = 0x00409340u;
    static constexpr std::uintptr_t GetShortcutSkill = 0x004333F0u;
    static constexpr std::uintptr_t GetCatchupCheat = 0x00409390u;
    static constexpr std::size_t AiGlueSkill = 0x760;
    static constexpr std::size_t AiGlueOutput = 0x76C;
    static constexpr std::size_t CheaterGlueSkill = 0x40;
    static constexpr std::uintptr_t RacerSkillSlot = 0x00892384u;
    static constexpr std::uintptr_t TrafficRacerSkillSlot = 0x0089270Cu;
    static constexpr std::uintptr_t RacerShortcutSkillSlot = 0x00892388u;
    static constexpr std::uintptr_t TrafficRacerShortcutSkillSlot = 0x00892710u;
    static constexpr std::uintptr_t RacerCatchupSlot = 0x00892240u;
    static constexpr std::uintptr_t TrafficRacerCatchupSlot = 0x008925C8u;
};
} // namespace NFSMWSDK::MW05::abi
