#pragma once

#include "core/listeners.hpp"
#include "input/input_listener.hpp"

#include <array>
#include <string>
#include <vector>

namespace cpa
{
class CInputSystem final
{
    struct Event
    {
        EInputKey key;
        EInputState state;
    };

    Listeners<IInputListener> m_listeners;
    std::array<bool, 256> m_down{};
    std::vector<Event> m_pending;
    bool m_installed = false;

public:
    CInputSystem() = default;
    CInputSystem(const CInputSystem&) = delete;
    CInputSystem& operator=(const CInputSystem&) = delete;

    bool Install();
    static EInputKey ConvertFromVirtualKey(std::uint32_t virtualKey);
    static std::string GetKeyName(EInputKey key);

    void AddListener(IInputListener* listener)
    {
        m_listeners.AddListener(listener);
    }

    void RemoveListener(IInputListener* listener)
    {
        m_listeners.RemoveListener(listener);
    }

    bool IsKeyDown(EInputKey key) const
    {
        const auto scanCode = static_cast<std::uint32_t>(key);
        return scanCode < m_down.size() && m_down[scanCode];
    }

    // Native adapter entry points; events are copied before the queue reuses
    // its borrowed node. Holding a key produces no repeated Pressed events.
    void OnNativeInputEvent(EInputKey key, EInputState state);
    void OnNativeKeyboardUpdated(bool focused);
};
} // namespace cpa
