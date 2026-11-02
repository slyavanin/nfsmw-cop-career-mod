#pragma once

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::x86
{
inline constexpr std::size_t PushImmediateByteSize = 2;
inline constexpr std::uint8_t JumpRelative = 0xE9;
inline constexpr std::uint8_t CallRelative = 0xE8;
inline constexpr std::uint8_t Nop = 0x90;
inline constexpr std::uint8_t PushImmediateByte = 0x6A;
inline constexpr std::size_t RelativeBranchSize = 5;
inline constexpr std::size_t RelativeDisplacementOffset = 1;
} // namespace NFSMWSDK::x86
