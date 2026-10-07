#pragma once

#include "platform/mw05/types.hpp"

#include <cstddef>
#include <cstdint>

namespace NFSPluginSDK::MW05
{
// Verified on speed.exe SHA256
// 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968,
// PE32/i386, ImageBase 0x00400000, file size 6029312.
// 644A2F..644A51 constructs these three words from the current input mapping.
// 628F56..628F63 copies them into a 12-byte native circular-queue element.
struct ActionData
{
    std::uint32_t id;
    std::int32_t slot;
    float value;
};
static_assert(sizeof(ActionData) == 0x0C);
static_assert(offsetof(ActionData, value) == 8);

// Only the verified prefix is modeled. The constructor 643FC0 initializes
// 50 elements, port=-1 and an ID returned by 633CD0. IDs are unique among
// live queues only: 633CF0..633D05 searches for the lowest unused integer.
struct ActionQueuePrefix
{
    std::int32_t count;
    std::int32_t tail;
    std::int32_t head;
    std::int32_t capacity;
    ActionData actions[50];
    std::int32_t port;
    std::uint32_t enabled;
    void* mappings;
    std::uint32_t config;
    const char* name;
    std::uint32_t uniqueId;
};
static_assert(offsetof(ActionQueuePrefix, port) == 0x268);
static_assert(offsetof(ActionQueuePrefix, uniqueId) == 0x27C);
static_assert(sizeof(ActionQueuePrefix) == 0x280);
} // namespace NFSPluginSDK::MW05

namespace cpa::nfs
{
namespace action_native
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
inline constexpr std::uint8_t kPortCheck[] = {0x3B, 0x86, 0x68, 0x02, 0, 0};
inline constexpr std::uint8_t kEnqueueCall[] = {0xE8, 0xA1, 0x4D, 0xFE, 0xFF};
inline constexpr std::uint8_t kMappingData[] = {0x89, 0x44, 0x24, 0x18, 0x89, 0x4C, 0x24, 0x20,
                                             0x89, 0x54, 0x24, 0x1C};
} // namespace action_native

bool InstallActionHooks();
} // namespace cpa::nfs
