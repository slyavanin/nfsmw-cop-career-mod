#pragma once
#include <cstdint>
namespace game::mw05
{
struct CarRecord final
{
    static constexpr std::uint32_t RecordCategoryMask = 0x000F0000u;
    static constexpr std::uint32_t CareerRecordBit = 0x00000002u;
    static constexpr std::uint32_t PrizeRecordBit = 0x00000040u;
    static constexpr std::uint32_t RecordSubtypeMask = 0x0000FFFFu;
};
} // namespace game::mw05
