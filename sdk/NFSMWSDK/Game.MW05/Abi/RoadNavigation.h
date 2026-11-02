#pragma once
#include <cstdint>
#include <cstddef>

namespace NFSMWSDK::MW05::abi
{
// Supported speed.exe: 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
struct RoadNavigation final
{
    static constexpr std::uint8_t ConstructSignature[] = {
        0x6a,
        0xff,
        0x68,
        0x4a,
        0x1c,
        0x88,
        0,
        0x64,
        0xa1,
        0,
        0,
        0,
        0,
        0x50,
        0x64,
        0x89
    };
    static constexpr std::uint8_t DestroySignature[] = {
        0x6a,
        0xff,
        0x68,
        0xda,
        0x19,
        0x88,
        0,
        0x64,
        0xa1,
        0,
        0,
        0,
        0,
        0x50,
        0x64,
        0x89
    };
    static constexpr std::uint8_t InitializeSignature[] = {
        0x8b,
        0x54,
        0x24,
        0x10,
        0x53,
        0x8b,
        0x5c,
        0x24,
        0x08,
        0x56,
        0x57,
        0x8b,
        0x7c,
        0x24,
        0x14,
        0x8b
    };
    static constexpr std::uint8_t AdvanceSignature[] = {
        0x83,
        0xec,
        0x08,
        0x56,
        0x8b,
        0xf1,
        0x8a,
        0x46,
        0x50,
        0x84,
        0xc0,
        0x0f,
        0x84,
        0x10,
        0x01,
        0
    };

    static constexpr std::size_t Size = 0x2F0;
    static constexpr std::size_t Type = 0x78;
    static constexpr std::size_t Valid = 0x50;
    static constexpr std::size_t Position = 0x98;
    static constexpr std::size_t Heading = 0xBC;
    static constexpr int DirectionMode = 2;

    static constexpr std::uintptr_t Construct = 0x77B9E0;
    static constexpr std::uintptr_t Destroy = 0x76E220;
    static constexpr std::uintptr_t Initialize = 0x7862D0;
    static constexpr std::uintptr_t Advance = 0x77BBA0;
};
} // namespace NFSMWSDK::MW05::abi
