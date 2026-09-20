#pragma once
#include <cstdint>

namespace game::mw05
{
struct AbilityKey final
{
    static constexpr std::uint8_t KeyStateInstructionSuffix[] = {0xFF, 0xD6, 0x66, 0x85, 0xC0};
};
} // namespace game::mw05
