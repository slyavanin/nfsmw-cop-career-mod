#pragma once
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct HelicopterHooks final
{
    static constexpr std::uint8_t HelicopterTargetLevelProfileSignature[] = {0x8B, 0x06, 0x8B, 0xCE, 0xFF, 0x50, 0x10};
    static constexpr std::uint8_t HelicopterTargetLevelContinuationSignature[] = {
        0x85,
        0xC0,
        0x74,
        0x1B,
        0x8B,
        0x48,
        0x08
    };
    static constexpr std::uint8_t HelicopterPursuitLevelProfileSignature[] = {0x8B, 0x10, 0x8B, 0xC8, 0xFF, 0x52, 0x10};
    static constexpr std::uint8_t HelicopterPursuitLevelContinuationSignature[] = {
        0x85,
        0xC0,
        0x0F,
        0x84,
        0xFA,
        0x00,
        0x00,
        0x00
    };
};
}
