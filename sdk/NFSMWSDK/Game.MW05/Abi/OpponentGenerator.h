#pragma once
#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct OpponentGenerator final
{
    static constexpr std::uint8_t GenerateOpponentsSignature[16] = {
        0x6a,
        0xff,
        0x68,
        0x58,
        0x69,
        0x87,
        0,
        0x64,
        0xa1,
        0,
        0,
        0,
        0,
        0x50,
        0x64,
        0x89
    };
    static constexpr std::uint8_t CreateListNodeSignature[16] = {
        0x6a,
        0,
        0x6a,
        0x0c,
        0xb9,
        0x30,
        0x5b,
        0x92,
        0,
        0xe8,
        0xa2,
        0x61,
        0xfc,
        0xff,
        0x85,
        0xc0
    };
    static constexpr std::uint8_t DestroyListSignature[16] = {
        0x56,
        0x8b,
        0xf1,
        0xe8,
        0xf8,
        0xfc,
        0xff,
        0xff,
        0x8b,
        0x46,
        0x04,
        0x85,
        0xc0,
        0x74,
        0x0f,
        0x6a
    };

    static constexpr std::uintptr_t GenerateOpponents = 0x61D8E0;
    static constexpr std::uintptr_t CreateListNode = 0x60C820;
    static constexpr std::uintptr_t DestroyList = 0x60C840;
};
} // namespace NFSMWSDK::MW05::abi
