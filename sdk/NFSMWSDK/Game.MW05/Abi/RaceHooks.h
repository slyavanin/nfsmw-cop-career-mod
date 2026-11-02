#pragma once
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct RaceHooks final
{
    static constexpr std::uint8_t OffRoadNullTargetReturnCode[] = {
        0x8B,
        0x84,
        0x24,
        0xA0,
        0,
        0,
        0,
        // mov eax,[esp+A0]
        0xD9,
        0x44,
        0x24,
        0x10,
        // fld target.x
        0xD8,
        0x64,
        0x24,
        0x68,
        0xD9,
        0x18,
        // fsub own.x; fstp [eax]
        0xD9,
        0x44,
        0x24,
        0x14,
        // fld target.y
        0xD8,
        0x64,
        0x24,
        0x6C,
        0xD9,
        0x58,
        0x04,
        0xD9,
        0x44,
        0x24,
        0x18,
        // fld target.z
        0xD8,
        0x64,
        0x24,
        0x70,
        0xD9,
        0x58,
        0x08,
        0x5D,
        0x5B // pop ebp; pop ebx
    };
};
} // namespace NFSMWSDK::MW05::abi
