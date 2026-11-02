#pragma once

#include <NFSMWSDK/Game.MW05/Types.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05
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
} // namespace NFSMWSDK::MW05
