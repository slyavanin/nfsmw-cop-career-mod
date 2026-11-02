#pragma once
#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct RacerTireDamage final
{
    static constexpr std::uint8_t EnableSimplePhysicsSignature[] = {0x8B, 0x01, 0x56, 0x8B, 0xF1, 0xFF, 0x50, 0x08};
    static constexpr std::uint8_t DisableSimplePhysicsSignature[] = {0x8B, 0x01, 0x83, 0xEC, 0x1C, 0x53, 0x8B, 0xD9};
    static constexpr std::uint8_t GetTireDamageSignature[] = {0x8B, 0x44, 0x24, 0x04, 0x83, 0xF8, 0x04};
    static constexpr std::uint8_t SpikeableHandleSignature[] = {0xB8, 0x70, 0xCC, 0x68, 0x00, 0xC3};

    static constexpr std::uintptr_t EnableSimplePhysics = 0x00415E50u;
    static constexpr std::uintptr_t DisableSimplePhysics = 0x00415E80u;
    static constexpr std::uintptr_t SpikeableHandle = 0x0068CC70u;
    static constexpr std::uintptr_t GetTireDamage = 0x0068CC80u;
    static constexpr std::uintptr_t EnableSlots[] = {0x00892350u, 0x008926D8u};
    static constexpr std::size_t DamageSlot = 1;
    static constexpr std::size_t DisableSimplePhysicsSlot = 39;
    static constexpr unsigned WheelCount = 4;
};
} // namespace NFSMWSDK::MW05::abi
