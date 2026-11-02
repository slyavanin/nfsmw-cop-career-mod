#pragma once
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct CarModelAttributes final
{
    static constexpr std::uint8_t ModelNameHashSignature[] = {0x8B, 0x44, 0x24, 0x04, 0x85, 0xC0};
    static constexpr std::uint8_t FindCollectionSignature[] = {0xA1, 0xBC, 0xDC, 0x90, 0x00, 0x56};
    static constexpr std::uint8_t ConstructPvehicleSignature[] = {0x6A, 0xFF, 0x68, 0x98, 0xCD, 0x86, 0x00};
    static constexpr std::uint8_t GetAttributeSignature[] = {0x8B, 0x49, 0x04, 0x85, 0xC9, 0x74, 0x05};
    static constexpr std::uint8_t DestroyAttributeSignature[] = {0x8B, 0x41, 0x04, 0x85, 0xC0, 0x74, 0x2A};
    static constexpr std::uint8_t InitializeCarTypeSignature[] = {
        0x64,
        0xA1,
        0,
        0,
        0,
        0,
        0x6A,
        0xFF,
        0x68,
        0x68,
        0x20,
        0x87,
        0
    };
};
} // namespace NFSMWSDK::MW05::abi
