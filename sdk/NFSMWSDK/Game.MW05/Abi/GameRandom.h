#pragma once
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct Random final
{
    static constexpr std::uint8_t IntegerSignature[] = {
        0x56,
        0x8b,
        0x74,
        0x24,
        0x08,
        0x85,
        0xf6,
        0x75,
        0x04,
        0x33,
        0xc0,
        0x5e,
        0xc3,
        0x8b,
        0x0d,
        0xe0
    };

    static constexpr std::uintptr_t Integer = 0x45DA30;
};
} // namespace NFSMWSDK::MW05::abi
