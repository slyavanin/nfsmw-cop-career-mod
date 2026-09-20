#pragma once
#include <cstdint>

namespace game::mw05
{
struct Pursuit final
{
    static constexpr std::uint8_t FormationTypeSignature[] = {0x8B, 0x81, 0xC0, 0, 0, 0, 0xC3};
    static constexpr std::uint8_t CollapseActiveSignature[] = {0x8A, 0x81, 0xB8, 0, 0, 0, 0xC3};
};
} // namespace game::mw05
