#pragma once

#include "action/action.hpp"

namespace cpa
{
// Passive observers of actions accepted by native queues, before gameplay
// consumers apply their own gates. The same ID may occur in different queues;
// use source.queueId/slot when selecting a context. No event is consumed here.
// Notifications run after the native input pump. Remove before destruction;
// never recursively update native input from a callback.
struct IActionListener
{
    virtual ~IActionListener() = default;
    virtual void OnAction(const ActionEvent& event) = 0;

    // Clear any consumer-owned held state. A reset is not a physical release.
    // Also delivered when a queue is destroyed, even without ACTION_FLUSH.
    virtual void OnActionsReset(const ActionSource&) {}
};
} // namespace cpa
