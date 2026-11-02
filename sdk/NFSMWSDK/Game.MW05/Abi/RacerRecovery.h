#pragma once
#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct RacerRecovery final
{
    static constexpr std::uint8_t RecoveryQuerySignature[] = {0x8B, 0x11, 0xFF, 0x52, 0x14};
    static constexpr std::uint8_t RecoveryBranchSignature[] = {0x83, 0xF8, 0x01, 0x75, 0x02, 0x8A, 0xD8};
    static constexpr std::uint8_t RecoveryMultiplierSignature[] = {0xD8, 0x0D, 0x98, 0x0E, 0x89, 0x00};
    static constexpr std::uint8_t BaseRateBytes[] = {0x00, 0x00, 0x80, 0x3E};
    static constexpr std::uint8_t ThresholdBytes[] = {0x00, 0x00, 0xA0, 0x40};

    static constexpr std::uintptr_t RecoveryQuery = 0x00444477u;
    static constexpr std::uintptr_t RecoveryMultiplier = 0x004444D0u;
    static constexpr std::uintptr_t RigidVehicleHandle = 0x004039E0u;
    static constexpr std::size_t GetInvulnerabilitySlot = 5;
    static constexpr std::uintptr_t BaseRate = 0x008910F0u;
    static constexpr std::uintptr_t Threshold = 0x00890DA4u;
};
} // namespace NFSMWSDK::MW05::abi
