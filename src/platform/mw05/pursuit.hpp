#pragma once
#include <cstdint>

namespace game::mw05
{
struct Pursuit final
{
    static constexpr std::uintptr_t RequestPendingRead = 0x0041954Cu;
    static constexpr std::uint8_t RequestPendingReadSignature[] = {0x8A, 0x9E, 0x90, 1, 0, 0};
    // Local speed.exe SHA256 (2026-10-13):
    // 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968
    static constexpr std::uintptr_t RoadblockGetter = 0x00433980u;
    static constexpr std::uintptr_t RoadblockPendingGetter = 0x00433B80u;
    static constexpr std::uintptr_t RoadblockCountGetter = 0x00433AD0u;
    static constexpr std::uint8_t RoadblockSignature[] = {0x8B, 0x81, 0x84, 0, 0, 0, 0xC3};
    static constexpr std::uint8_t RoadblockPendingSignature[] = {0x8A, 0x81, 0x90, 1, 0, 0, 0xC3};
    static constexpr std::uint8_t RoadblockCountSignature[] = {0x8B, 0x81, 0x58, 1, 0, 0, 0xC3};

    static constexpr std::uint8_t FormationTypeSignature[] = {0x8B, 0x81, 0xC0, 0, 0, 0, 0xC3};
    static constexpr std::uint8_t CollapseActiveSignature[] = {0x8A, 0x81, 0xB8, 0, 0, 0, 0xC3};
};
} // namespace game::mw05
