#pragma once
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct AbilityKey final
{
    static constexpr std::uint8_t KeyStateInstructionSuffix[] = {0xFF, 0xD6, 0x66, 0x85, 0xC0};
};
} // namespace NFSMWSDK::MW05::abi
