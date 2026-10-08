#pragma once

#include "action/action_listener.hpp"
#include "core/listeners.hpp"

#include "input/input_listener.hpp"

#include <functional>
#include <utility>
#include <string>
#include <vector>

namespace cpa
{
// Values match the native InputMapping modes (6449DD/642CE5 jump tables).
enum class ActionTrigger : std::uint32_t { Analog = 0, Press = 1, Release = 2 };
struct ActionDefinition
{
    std::string name;
    ActionTrigger trigger;
    EInputKey key;
    std::string context = "InputPlayer";
    std::string label;
    std::wstring russianLabel;
};
struct PressActionDefinition
{
    std::string name;
    std::string label;
    EInputKey key;
    std::wstring russianLabel;
    std::string context = "InputPlayer";
};
struct RegisteredAction
{
    EAction id;
    ActionDefinition definition;
    IActionListener* receiver = nullptr;
    std::function<void(const ActionEvent&)> onPress;
};

class CActionSystem final
{
    struct Notification
    {
        ActionEvent event;
        bool reset;
    };

    Listeners<IActionListener> m_listeners;
    std::vector<Notification> m_pending;
    std::vector<RegisteredAction> m_actions;
    std::uint64_t m_updateSerial = 0;
    bool m_registrationClosed = false;
    bool m_installed = false;
    bool m_dispatching = false;

public:
    CActionSystem() = default;
    CActionSystem(const CActionSystem&) = delete;
    CActionSystem& operator=(const CActionSystem&) = delete;

    // Declare before Install; names/definitions then live for the process.
    // NULL_ACTION means invalid, conflicting, late or unsupported declaration.
    EAction RegisterAction(ActionDefinition definition);
    // Callback shares the listener lifetime: RemoveListener disconnects it.
    template<class Receiver>
    EAction RegisterPress(PressActionDefinition definition, Receiver* receiver,
                          void (Receiver::*handler)(const ActionEvent&))
    {
        if (!receiver || !handler || m_registrationClosed) return EAction::NULL_ACTION;
        const auto id = RegisterAction({std::move(definition.name), ActionTrigger::Press, definition.key,
            std::move(definition.context), std::move(definition.label), std::move(definition.russianLabel)});
        if (id == EAction::NULL_ACTION) return id;
        for (auto& action : m_actions)
        {
            if (action.id != id) continue;
            if (action.receiver) return EAction::NULL_ACTION;
            action.receiver = receiver;
            action.onPress = [receiver, handler](const ActionEvent& event) { (receiver->*handler)(event); };
            AddListener(receiver);
            break;
        }
        return id;
    }
    const RegisteredAction* FindAction(EAction id) const;
    std::string GetKeyName(EAction id) const;
    const std::vector<RegisteredAction>& GetRegisteredActions() const { return m_actions; }
    std::uint64_t UpdateSerial() const { return m_updateSerial; }
    // Gameplay thread only. True means accepted by a matching native queue,
    // not that its gameplay operation succeeded. Uses logical port 0 by default.
    bool Invoke(EAction action, float value = 1.0f, std::int32_t slot = 0);
    bool Install();
    void AddListener(IActionListener* listener) { m_listeners.AddListener(listener); }
    void RemoveListener(IActionListener* listener)
    {
        m_listeners.RemoveListener(listener);
        for (auto& action : m_actions)
        {
            if (action.receiver != listener) continue;
            action.receiver = nullptr;
            action.onPress = {};
        }
    }

    // Adapter copies all data; no borrowed game pointers survive these calls.
    void OnNativeAction(EAction action, float value, ActionSource source);
    void OnNativeReset(ActionSource source);
    void OnNativeUpdateCompleted();
};
} // namespace cpa
