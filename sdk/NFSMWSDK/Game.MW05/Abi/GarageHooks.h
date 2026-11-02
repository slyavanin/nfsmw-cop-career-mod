#pragma once
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct GarageHooks final
{
    static constexpr std::uint8_t BuildDealerCarListSignature[] = {0x83, 0xEC, 0x0C, 0x53, 0x8B, 0xD9};
    static constexpr std::uint8_t GetDealerCarPriceSignature[] = {0x8B, 0x41, 0x04, 0x83, 0xEC, 0x14};
    static constexpr std::uint8_t GetSmsMessageSignature[] = {0x8B, 0x44, 0x24, 0x04, 0x3D, 0x96, 0x00, 0x00, 0x00};
    static constexpr std::uint8_t GetLocalizedStringSignature[] = {0x53, 0x8B, 0x1D, 0x80, 0xCF, 0x91, 0x00};
    static constexpr std::uint8_t MailboxMessageLimitSignature[] = {0xBF, 0x95, 0x00, 0x00, 0x00};
};
} // namespace NFSMWSDK::MW05::abi
