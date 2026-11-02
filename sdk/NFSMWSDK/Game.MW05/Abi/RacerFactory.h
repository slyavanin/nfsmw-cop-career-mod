#pragma once
#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct VehicleFactory final
{
    static constexpr std::uint8_t MatchPerformanceSignature[] = {0x6a, 0xff, 0x68, 0x28, 0xae, 0x87, 0x00};
    static constexpr std::uint8_t ConstructVehicleSignature[16] = {
        0x64,
        0xa1,
        0,
        0,
        0,
        0,
        0x6a,
        0xff,
        0x68,
        0x7c,
        0xbd,
        0x87,
        0,
        0x50,
        0x64,
        0x89
    };
    static constexpr std::uint8_t InitVehicleParamTypeSignature[16] = {
        0x64,
        0xa1,
        0,
        0,
        0,
        0,
        0x8a,
        0x0d,
        0xfc,
        0xd8,
        0x90,
        0,
        0x6a,
        0xff,
        0x68,
        0xee
    };

    static constexpr std::uintptr_t ConstructVehicle = 0x689820;
    static constexpr std::uintptr_t InitVehicleParamType = 0x4040F0;
    static constexpr std::uintptr_t MatchPerformance = 0x67C310u;
};
} // namespace NFSMWSDK::MW05::abi
