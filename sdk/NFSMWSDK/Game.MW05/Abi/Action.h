#pragma once

#include <NFSMWSDK/Game.MW05/Types/ActionQueue.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi::action_native
{
// thiscall bool(queue, const ActionData*), AL result, ret 4 at 644173.
// Rejects a different port at 6440BB, then enqueues at 64416A. Unlike the
// InputPlayer OnAction call at 6A89EA, this argument has no extra indirection.
inline constexpr std::uintptr_t kEnqueue = 0x006440B0;
inline constexpr std::uint8_t kEnqueuePrefix[] = {0x56, 0x57, 0x8B, 0x7C, 0x24, 0x0C};
inline constexpr std::uintptr_t kReset = 0x00642D70;
inline constexpr std::uint8_t kResetPrefix[] = {0xC7, 0x01, 0, 0, 0, 0};
inline constexpr std::uintptr_t kDestroy = 0x006466B0;
inline constexpr std::uint8_t kDestroyPrefix[] = {0x6A, 0xFF, 0x68, 0x18, 0x9E, 0x87, 0};
// thiscall void(manager), plain ret at 645F03. Both replay (644180) and
// device/mapping updates (6450C0 -> 6448E0) finish before observers run.
inline constexpr std::uintptr_t kUpdate = 0x00645EC0;
inline constexpr std::uint8_t kUpdatePrefix[] = {0x56, 0x8B, 0xF1, 0x80, 0x3E, 0};
// Reset/destroy are thiscall void(queue), plain ret at 642DAD/64672A.
// All four stolen prefixes contain whole instructions, no relative operands.
inline constexpr std::uintptr_t kPortCheckAddress = 0x006440BB;
inline constexpr std::uint8_t kPortCheck[] = {0x3B, 0x86, 0x68, 0x02, 0, 0};
inline constexpr std::uintptr_t kEnqueueCallAddress = 0x0064416A;
inline constexpr std::uint8_t kEnqueueCall[] = {0xE8, 0xA1, 0x4D, 0xFE, 0xFF};
inline constexpr std::uintptr_t kMappingDataAddress = 0x00644A3A;
inline constexpr std::uint8_t kMappingData[] = {0x89, 0x44, 0x24, 0x18, 0x89, 0x4C, 0x24, 0x20,
                                             0x89, 0x54, 0x24, 0x1C};
} // namespace NFSMWSDK::MW05::abi::action_native
