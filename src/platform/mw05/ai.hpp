#pragma once

#include "ai/ai_goal.hpp"
#include "ai/ai_action.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace game::mw05
{
// speed.exe SHA256 325304a2...d56a968. Offsets below are relative to
// the verified cop IVehicleAI, not the primary AIVehicle object.
struct AI final
{
    static constexpr std::size_t CurrentGoal = 0x6C;
    static constexpr std::size_t GoalName = 0x78;
    static constexpr std::size_t GoalCurrentAction = 0x04;
    static constexpr std::size_t ActionName = 0x38;
    static constexpr std::size_t Target = 0x54;
    static constexpr std::uintptr_t IsCurrentGoal = 0x00431D90;
    static constexpr std::uintptr_t IsCurrentAction = 0x00431DC0;
    static constexpr std::uint8_t IsCurrentGoalSignature[] = {
        0x8B, 0x44, 0x24, 0x04, 0x8B, 0x00, 0x2B, 0x41, 0x78,
        0xF7, 0xD8, 0x1B, 0xC0, 0x40, 0xC2, 0x04, 0x00
    };
    static constexpr std::uint8_t IsCurrentActionSignature[] = {
        0x8B, 0x41, 0x6C, 0x85, 0xC0, 0x74, 0x16, 0x8B, 0x40, 0x04,
        0x85, 0xC0, 0x8B, 0x4C, 0x24, 0x04, 0x8B, 0x09, 0x74, 0x09,
        0x3B, 0x48, 0x38
    };
};

const char* GetName(cpa::nfs::AIGoal goal);
const char* GetName(cpa::nfs::AIAction action);
bool GetHash(cpa::nfs::AIGoal goal, std::uint32_t& hash);
bool GetHash(cpa::nfs::AIAction action, std::uint32_t& hash);
std::optional<cpa::nfs::AIGoal> FindGoal(std::uint32_t hash);
std::optional<cpa::nfs::AIAction> FindAction(std::uint32_t hash);
} // namespace game::mw05
