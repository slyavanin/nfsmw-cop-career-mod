#pragma once

#include <cstddef>
#include <cstdint>

namespace cpa::nfs::mw05::quick_race_options
{
// speed.exe SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// UIQRTrackOptions::Setup calls SelectOption(this, 0) after every native
// race-type setup. Add our row at this boundary, before selection/layout.
inline constexpr std::uintptr_t SelectCall = 0x007BA9F3u;
inline constexpr std::uint8_t SelectCallBytes[] = {0xE8, 0xA8, 0xB4, 0xDE, 0xFF};
inline constexpr std::uintptr_t SelectOption = 0x005A5EA0u;
inline constexpr std::uintptr_t ConstructToggle = 0x00589300u;
inline constexpr std::uintptr_t AddToggle = 0x00588570u;
inline constexpr std::uintptr_t Allocate = 0x00652AD0u;
inline constexpr std::uintptr_t TrafficToggleVtable = 0x008B7850u;
inline constexpr std::uintptr_t SetTextLanguageHash = 0x00515C00u;
inline constexpr std::size_t ToggleSize = 0x5Cu;
inline constexpr std::size_t VirtualCount = 15u;
inline constexpr std::size_t ReactSlot = 1u;
inline constexpr std::size_t RefreshSlot = 3u;
inline constexpr std::size_t Label = 0x2Cu;
inline constexpr std::size_t Value = 0x30u;
inline constexpr std::size_t Changed = 0x2Au;
// React(this, ownerPackage, message), ret 8 at 7AC302.
inline constexpr std::uint32_t Left = 0x9120409Eu;
inline constexpr std::uint32_t Right = 0xB5971BF1u;
} // namespace cpa::nfs::mw05::quick_race_options
