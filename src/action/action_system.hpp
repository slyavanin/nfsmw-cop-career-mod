#pragma once

#include "action/action_listener.hpp"
#include "core/listeners.hpp"

#include <vector>

namespace cpa
{
class CActionSystem final
{
    struct Notification
    {
        ActionEvent event;
        bool reset;
    };

    Listeners<IActionListener> m_listeners;
    std::vector<Notification> m_pending;
    bool m_installed = false;
    bool m_dispatching = false;

public:
    CActionSystem() = default;
    CActionSystem(const CActionSystem&) = delete;
    CActionSystem& operator=(const CActionSystem&) = delete;

    bool Install();
    void AddListener(IActionListener* listener) { m_listeners.AddListener(listener); }
    void RemoveListener(IActionListener* listener) { m_listeners.RemoveListener(listener); }

    // Adapter copies all data; no borrowed game pointers survive these calls.
    void OnNativeAction(EAction action, float value, ActionSource source);
    void OnNativeReset(ActionSource source);
    void OnNativeUpdateCompleted();
};
} // namespace cpa
