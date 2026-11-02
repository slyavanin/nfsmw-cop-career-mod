#pragma once

#include "ai/ai_action.hpp"
#include "ai/ai_goal.hpp"

#include <cstdint>
#include <optional>

namespace cpa::nfs
{
const char* GetName(AIGoal goal);
const char* GetName(AIAction action);
bool GetHash(AIGoal goal, std::uint32_t& hash);
bool GetHash(AIAction action, std::uint32_t& hash);
std::optional<AIGoal> FindGoal(std::uint32_t hash);
std::optional<AIAction> FindAction(std::uint32_t hash);
} // namespace cpa::nfs
