#include "input/input_system.hpp"
#include "platform/mw05/input.hpp"

namespace cpa
{
bool CInputSystem::Install()
{
    if (!m_installed)
    {
        m_installed = nfs::InstallInputHooks();
    }
    return m_installed;
}

void CInputSystem::OnNativeInputEvent(EInputKey key, EInputState state)
{
    const auto scanCode = static_cast<std::uint32_t>(key);
    if (scanCode >= m_down.size())
    {
        return;
    }
    const bool down = state == EInputState::Pressed;
    if (m_down[scanCode] == down)
    {
        return;
    }
    m_down[scanCode] = down;
    m_pending.push_back({key, state});
}

void CInputSystem::OnNativeKeyboardUpdated(bool focused)
{
    if (!focused)
    {
        // The stock update skips polling while inactive. Complete outstanding
        // presses once so a key released outside the game cannot stay latched.
        for (std::uint32_t scanCode = 0; scanCode < m_down.size(); ++scanCode)
        {
            OnNativeInputEvent(static_cast<EInputKey>(scanCode), EInputState::Released);
        }
    }

    std::vector<Event> events;
    events.swap(m_pending);
    for (const auto& event : events)
    {
        m_listeners.NotifyListeners([&event](IInputListener& listener)
        {
            listener.OnInputEvent(event.key, event.state);
        });
    }
}
} // namespace cpa
