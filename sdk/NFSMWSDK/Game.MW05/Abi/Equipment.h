#pragma once
#include <cstdint>
#include <cstddef>

namespace NFSMWSDK::MW05::abi::equipment
{
// Profile ABI for speed.exe SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
inline constexpr std::uint32_t CartCategory = 0x7802;
inline constexpr std::uintptr_t RemoveCar = 0x581370;
inline constexpr std::uintptr_t DebitCash = 0x56D7A0;
inline constexpr std::uint8_t RemoveSignature[] = {0x56,0x8B,0x74,0x24,0x08};
inline constexpr std::uint8_t DebitSignature[] = {0x8B,0x41,0x0C,0x8B,0x54,0x24,0x04};
inline constexpr std::uint32_t Category = 0x7800, TierCategory = 0x7801;
inline constexpr std::uint32_t LabelBase = 0xC9F13000;
inline constexpr std::uint32_t EquipmentIcon = 0x6E0CA66C;
inline constexpr std::uint32_t UpgradeIcon = 0xB8C8C0D4;
inline constexpr std::size_t ProfileMoney = 0xA8, ProfileCash = 0xB4;
} // namespace NFSMWSDK::MW05::abi::equipment
