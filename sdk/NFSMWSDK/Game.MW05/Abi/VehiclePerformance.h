#pragma once
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct VehiclePerformance final
{
    static constexpr std::uint8_t IsCustomizationPartLockedSignature[] = {0x8B, 0x44, 0x24, 0x04, 0x56, 0x8B, 0xF1};
    static constexpr std::uint8_t GetCustomizationUnlockHashSignature[] = {0x8B, 0x44, 0x24, 0x04, 0x83, 0xEC, 0x64};
    static constexpr std::uint8_t GetPhysicsUpgradeMaxLevelSignature[] = {0x6A, 0xFF, 0x68, 0x58, 0xA9, 0x87, 0x00};
};
} // namespace NFSMWSDK::MW05::abi
