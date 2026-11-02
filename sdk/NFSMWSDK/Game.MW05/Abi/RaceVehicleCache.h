#pragma once
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct RaceVehicleCache final
{
    static constexpr std::uint8_t QueryVehicleCacheSignature[] = {
        0x55,
        0x8b,
        0xe9,
        0x83,
        0xbd,
        0x60,
        0x19,
        0,
        0,
        0x01,
        0x56,
        0x74,
        0x69,
        0x8a,
        0x85,
        0x48
    };
};
} // namespace NFSMWSDK::MW05::abi
