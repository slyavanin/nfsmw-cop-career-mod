#include "platform/sdk.hpp"
#include "action/action_system.hpp"
#include <NFSMODSDK/Game.MW05/Action/ActionAbi.h>
#include "action/action_hooks.hpp"
#include <NFSMODSDK/Game.MW05/Action/ActionRegistryAbi.h>
#include "action/native_settings.hpp"
#include <NFSMODSDK/Game.MW05/Action/ActionSettingsAbi.h>

#include <algorithm>
#include <utility>

namespace cpa
{
EAction CActionSystem::RegisterAction(ActionDefinition definition)
{
    if (m_registrationClosed || definition.name.empty() || definition.name.size() >= mw05::abi::action_settings::kNameCapacity ||
        definition.name.find('\0') != std::string::npos || definition.context.empty() ||
        static_cast<std::uint32_t>(definition.key) == 0 ||
        static_cast<std::uint32_t>(definition.key) > 255 ||
        static_cast<std::uint32_t>(definition.trigger) > 2)
    {
        return EAction::NULL_ACTION;
    }
    for (const auto& action : m_actions)
    {
        if (action.definition.name == definition.name)
        {
            return action.definition.key == definition.key &&
                   action.definition.trigger == definition.trigger &&
                   action.definition.context == definition.context &&
                   action.definition.label == definition.label &&
                   action.definition.russianLabel == definition.russianLabel ? action.id : EAction::NULL_ACTION;
        }
    }
    if (m_actions.size() == mw05::abi::action_registry::kMaxAddedActions)
    {
        return EAction::NULL_ACTION;
    }
    // 138 is the game's not-found sentinel, never allocate it.
    const auto id = static_cast<EAction>(139 + m_actions.size());
    m_actions.push_back({id, std::move(definition), nullptr, {}});
    return id;
}

const RegisteredAction* CActionSystem::FindAction(EAction id) const
{
    for (const auto& action : m_actions)
    {
        if (action.id == id) return &action;
    }
    return nullptr;
}

std::string CActionSystem::GetKeyName(EAction id) const
{
    return nfs::GetRegisteredActionKeyName(id);
}

bool CActionSystem::Invoke(EAction action, float value, std::int32_t slot)
{
    return nfs::InvokeRegisteredAction(action, value, slot);
}

bool CActionSystem::Install()
{
    m_registrationClosed = true;
    if (!m_installed)
    {
        m_installed = nfs::InstallActionHooks();
    }
    return m_installed;
}

void CActionSystem::OnNativeAction(EAction action, float value, ActionSource source)
{
    if (action == EAction::NULL_ACTION || (action > EAction::ACTION_FLUSH && !FindAction(action)))
    {
        return;
    }
    const auto state = action >= EAction::ACTION_PLUGGED && action <= EAction::ACTION_FLUSH
        ? EActionState::System
        : (value == 0.0f ? EActionState::Released : EActionState::Pressed);
    m_pending.push_back({{action, state, value, source}, false});
}

void CActionSystem::OnNativeReset(ActionSource source)
{
    // The game discards pending native actions on reset. Do not subsequently
    // publish their copied counterparts as if they were still actionable.
    m_pending.erase(std::remove_if(m_pending.begin(), m_pending.end(),
        [source](const Notification& item)
        {
            return item.event.source.queueId == source.queueId;
        }), m_pending.end());
    m_pending.push_back({{EAction::NULL_ACTION, EActionState::System, 0.0f, source}, true});
}

void CActionSystem::OnNativeUpdateCompleted()
{
    if (m_dispatching)
    {
        return;
    }
    m_dispatching = true;
    ++m_updateSerial;
    std::vector<Notification> events;
    events.swap(m_pending);
    for (const auto& item : events)
    {
        m_listeners.NotifyListeners([this, &item](IActionListener& listener)
        {
            // A previous observer may have changed screen/world and destroyed
            // this queue. Suppress the rest of its old batch, including delivery
            // to later observers; the new reset is dispatched on the next pump.
            if (std::any_of(m_pending.begin(), m_pending.end(), [&item](const Notification& pending)
                {
                    return pending.reset && pending.event.source.queueId == item.event.source.queueId;
                }))
            {
                return;
            }
            if (item.reset)
            {
                listener.OnActionsReset(item.event.source);
            }
            else
            {
                const auto* action = FindAction(item.event.action);
                if (action && action->receiver == &listener && action->onPress &&
                    item.event.state == EActionState::Pressed)
                {
                    // Copy before invoking: the callback may disconnect itself.
                    const auto callback = action->onPress;
                    callback(item.event);
                }
                else
                {
                    listener.OnAction(item.event);
                }
            }
        });
    }
    m_dispatching = false;
}
} // namespace cpa
