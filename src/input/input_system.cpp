#include "input/input_system.hpp"
#include <NFSMODSDK/Game.MW05/Input/InputEvent.h>
#include "input/input_hooks.hpp"
#include <windows.h>
#include <cstdio>

namespace cpa
{
EInputKey CInputSystem::ConvertFromVirtualKey(std::uint32_t virtualKey)
{
    const UINT scan = MapVirtualKeyA(virtualKey, MAPVK_VK_TO_VSC_EX);
    return static_cast<EInputKey>((scan & 0x7F) | ((scan & 0xFF00) ? 0x80 : 0));
}

std::string CInputSystem::GetKeyName(EInputKey key)
{
    const auto scan = static_cast<std::uint32_t>(key);
    if (!scan || scan > 255) return "-";
    char name[128]{};
    const auto parameter = static_cast<LONG>(((scan & 0x7F) << 16) | ((scan & 0x80) << 17));
    if (!GetKeyNameTextA(parameter, name, sizeof(name)))
        std::snprintf(name, sizeof(name), "DIK %02X", static_cast<unsigned>(scan));
    return name;
}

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
