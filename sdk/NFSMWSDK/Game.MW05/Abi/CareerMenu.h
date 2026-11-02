#pragma once
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct CareerMenu final
{
    static constexpr std::uint32_t PoliceCareerIconHash = 0x508D9F58u;
    static constexpr std::uint32_t CareerLanguageHash = 0x5815A2B5u;
    static constexpr std::uint32_t StockCareerIconHash = 0x03704F3Du;
    static constexpr std::uint32_t ContinueCareerIconHash = 0x12BB5EA2u;
    static constexpr std::uint32_t NewCareerIconHash = 0x2C14AC23u;
    static constexpr std::uint32_t LoadCareerIconHash = 0xC6A1A6E0u;
    static constexpr std::uint32_t RapSheetIconHash = 0x2FD8B206u;
    static constexpr std::uint32_t ContinueLanguageHash = 0x8098A54Cu;
    static constexpr std::uint32_t TitleObjectHash1 = 0x03C458C1u;
    static constexpr std::uint32_t TitleObjectHash2 = 0xB5C74226u;
    static constexpr std::uint32_t CareerDataObjectHash = 0x403063CAu;
    static constexpr std::uint32_t BountyDataObjectHash = 0x322B18F9u;
    static constexpr std::uint32_t CashDataObjectHash = 0x1930B057u;
    static constexpr std::uint32_t CareerLabelObjectHash = 0x176B2D99u;
    static constexpr std::uint32_t BountyLabelObjectHash = 0x72E7EA88u;
    static constexpr std::uint32_t CashLabelObjectHash = 0x31B0D166u;
};
} // namespace NFSMWSDK::MW05::abi
