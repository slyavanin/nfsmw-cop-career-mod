#pragma once
#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
// speed.exe SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
struct VehicleSuspension final
{
    static constexpr std::uintptr_t SetOverride = 0x6857A0;
    static constexpr std::uintptr_t RemoveOverride = 0x683500;
    static constexpr std::uintptr_t CommitOverrides = 0x688370;
    static constexpr std::uintptr_t GetBehavior = 0x684B60;
    static constexpr std::uintptr_t Hash = 0x5CC240;
    static constexpr std::uintptr_t SuspensionKind = 0x92C658;
    static constexpr std::size_t VehicleInterface = 0xAC;
    static constexpr std::size_t OverrideSentinel = 0xC0; // relative to IVehicle
    static constexpr std::size_t OverridesPending = 0xC8;
    static constexpr std::size_t BehaviorKey = 0x3C;
    static constexpr std::uint8_t SetSignature[] = {0x83, 0xEC, 0x08, 0x8B, 0x44, 0x24, 0x0C, 0x53};
    static constexpr std::uint8_t RemoveSignature[] = {0x51, 0x56, 0x57, 0x8B, 0xF1};
    static constexpr std::uint8_t CommitSignature[] = {0x8A, 0x81, 0xC8, 0, 0, 0, 0x84, 0xC0};
    static constexpr std::uint8_t GetSignature[] = {0x51, 0x8B, 0x44, 0x24, 0x08, 0x56, 0x57};
    static constexpr std::uint8_t HashSignature[] = {0x8B, 0x44, 0x24, 0x04, 0x85, 0xC0, 0x74, 0x23};
};
}
