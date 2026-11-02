#pragma once
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct RacerVehicle final
{
    static constexpr std::uint8_t StartSignature[] = {
        0x53,
        0x55,
        0x56,
        0x8b,
        0xf1,
        0x8b,
        0x8e,
        0xf4,
        0xf8,
        0xff,
        0xff,
        0x85,
        0xc9,
        0x8d,
        0x9e,
        0x3c
    };
    static constexpr std::uint8_t SetOnGroundSignature[] = {
        0x6a,
        0xff,
        0x64,
        0xa1,
        0,
        0,
        0,
        0,
        0x68,
        0x58,
        0xb7,
        0x87,
        0
    };
    static constexpr std::uint8_t DeactivateSignature[] = {0x8b, 0x01, 0x6a, 0, 0xff, 0x50, 0x34, 0xc3};

    static constexpr std::uintptr_t Start = 0x423010;
    static constexpr std::uintptr_t SetOnGround = 0x685810;
    static constexpr std::uintptr_t Deactivate = 0x6693C0;
    static constexpr int DefaultStartMode = 0;
};
} // namespace NFSMWSDK::MW05::abi
