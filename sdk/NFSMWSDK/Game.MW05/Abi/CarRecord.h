#pragma once
#include <cstdint>
#include <cstddef>

namespace NFSMWSDK::MW05::abi
{
struct CarRecord final
{
    static constexpr std::size_t CustomizationHandle = 0x10;
    static constexpr std::size_t CareerHandle = 0x11;
    static constexpr std::uint8_t CreateCareerCarSignature[] = {0x56, 0x68, 0x02, 0x00, 0x0F, 0x00, 0x8B, 0xF1};
    static constexpr std::uint32_t RecordCategoryMask = 0x000F0000u;
    static constexpr std::uint32_t CareerRecordBit = 0x00000002u;
    static constexpr std::uint32_t PrizeRecordBit = 0x00000040u;
    static constexpr std::uint32_t RecordSubtypeMask = 0x0000FFFFu;
};
} // namespace NFSMWSDK::MW05::abi
