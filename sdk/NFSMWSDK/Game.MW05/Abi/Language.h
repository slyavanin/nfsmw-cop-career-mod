#pragma once
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct Language final
{
    static constexpr std::uint8_t GetLocalizedStringSignature[] = {0x53, 0x8B, 0x1D, 0x80, 0xCF, 0x91, 0x00};
    static constexpr std::uint8_t EncodeFrontendTextSignature[] = {
        0x8B,
        0x44,
        0x24,
        0x0C,
        0x8B,
        0x4C,
        0x24,
        0x08,
        0x8B,
        0x54,
        0x24,
        0x04,
        0x50,
        0x51
    };
};
} // namespace NFSMWSDK::MW05::abi
