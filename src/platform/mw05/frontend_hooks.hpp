#pragma once
#include "platform/x86.hpp"
#include <cstdint>

namespace game::mw05
{
struct FrontendHooks final
{
    static constexpr std::uint8_t MinimapRacerIsActiveSignature[] = {0xFF, 0x92, 0x88, 0, 0, 0};
    static constexpr std::uint8_t MinimapPoliceVisibilityGateSignature[] = {0x8A, 0x0D, 0x00, 0xCF, 0x91, 0x00};
    static constexpr std::uint8_t MinimapUpdatePoliceSignature[] = {cpa::x86::CallRelative, 0xFE, 0xC0, 0xFD, 0xFF};
};
} // namespace game::mw05
