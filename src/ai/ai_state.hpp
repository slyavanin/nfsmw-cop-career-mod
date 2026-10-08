#pragma once

#include "ai/ai_goal.hpp"
#include "ai/ai_action.hpp"
#include "ai/ai_target_kind.hpp"
#include "core/vector3.hpp"
#include "world/world_vehicle_ref.hpp"

#include <cstdint>
#include <optional>

namespace cpa::nfs
{
// A value snapshot. Unreadable data, absent objects and unrecognized hashes
// are distinct; native AIGoalNone/AIActionNone are real catalog entries.
struct AIState
{
    bool goalAvailable = false;
    bool hasGoal = false;
    std::uint32_t goalHash = 0;
    std::optional<AIGoal> goal;
    bool actionAvailable = false;
    bool hasAction = false;
    std::uint32_t actionHash = 0;
    std::optional<AIAction> action;
    AITargetKind targetKind = AITargetKind::Unknown;
    bool positionAvailable = false;
    Vector3 targetPosition{};
    // Empty for positional or non-vehicle targets, or an unavailable world.
    WorldVehicleRef targetVehicle{};
};
} // namespace cpa::nfs
