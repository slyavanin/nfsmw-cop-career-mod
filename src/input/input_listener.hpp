#pragma once

#include <cstdint>

namespace cpa
{
// Physical DirectInput keyboard scan code (DIK_*, 0..255), not a Win32 VK
// or a character. Left/right modifiers and extended keys remain distinct.
using InputKey = std::uint32_t;

enum class EInputState
{
    Pressed,
    Released
};

// Synchronous notifications after the stock KeyboardDevice update completes.
// Remove the listener before destruction; do not recursively poll native input.
struct IInputListener
{
    virtual ~IInputListener() = default;
    virtual void OnInputEvent(InputKey key, EInputState state) = 0;
};
} // namespace cpa
