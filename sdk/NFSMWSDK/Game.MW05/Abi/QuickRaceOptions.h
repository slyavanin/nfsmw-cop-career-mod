#pragma once

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi::quick_race_options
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
inline constexpr std::uintptr_t ExpectedTrafficToggleVtable[] = {
    0x007B4BC0u,
    0x007AC2A0u,
    0x00574540u,
    0x007AC310u,
    0x00589390u,
    0x005745B0u,
    0x005745F0u,
    0x00589410u,
    0x00589440u,
    0x00574630u,
    0x00574660u,
    0x0051A6C0u,
    0x00574480u,
    0x005744E0u,
    0x00574670u
};
} // namespace NFSMWSDK::MW05::abi::quick_race_options

namespace NFSMWSDK::MW05::abi
{
struct QuickRaceOptions final
{
    static constexpr std::uint8_t ConstructToggleSignature[] = {0x8A, 0x54, 0x24, 0x04, 0x8B, 0xC1, 0x33, 0xC9};
    static constexpr std::uint8_t AddToggleSignature[] = {0x83, 0xEC, 0x08, 0x56, 0x8B, 0xF1};
    static constexpr std::uint8_t SelectOptionSignature[] = {0x55, 0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x2C};
    static constexpr std::uint8_t SetTextLanguageHashSignature[] = {0x56, 0x8B, 0x74, 0x24, 0x08, 0x85, 0xF6};
};
} // namespace NFSMWSDK::MW05::abi
