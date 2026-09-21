#pragma once
#include <cstdint>

namespace game::mw05
{
struct PoliceNotifications final
{
    static constexpr std::uint8_t SetPursuitBoardTakedownCountSignature[] = {
        0x83,
        0xEC,
        0x40,
        0x53,
        0x8B,
        0x5C,
        0x24,
        0x48
    };
};
} // namespace game::mw05
