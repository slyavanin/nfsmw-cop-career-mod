#pragma once

#include "platform/mw05/types.hpp"

#include <cstddef>
#include <cstdint>

namespace NFSPluginSDK::MW05
{
// speed.exe SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// 7F21FD..7F2231: compare DI state bytes, source+8=1, category=1,
// action=(~(state>>7)&1)|2; scan index at +10. 7F2548 queues the event.
// 7F3156 copies +4..+20; +24 is the queue link, not part of the event.
struct InputEvent
{
    std::uint32_t vtable;
    void* device;
    std::uint32_t action;
    std::uint32_t category;
    std::uint32_t scanCode;
    std::uint32_t timestamp;
    std::uint32_t virtualKey;
    std::uint32_t character;
    std::uint32_t modifiers;
};
static_assert(sizeof(InputEvent) == 0x24);
static_assert(offsetof(InputEvent, scanCode) == 0x10);
} // namespace NFSPluginSDK::MW05

namespace cpa::nfs
{
bool InstallInputHooks();
} // namespace cpa::nfs
