#pragma once

#include "platform/mw05/types.hpp"
#include "ui/hud/hud_widgets.hpp"

#include <cstddef>
#include <cstdint>

namespace cpa::career
{
bool InstallPoliceMilestones();
void CancelMilestonePursuit();
bool HasPendingMilestonePursuit();
bool UpdateMilestonePursuit(native::IVehicle* vehicle, native::ISimable* simable, std::uint32_t now);
nfs::PursuitMilestoneDisplay MilestoneHud();
void NotifyMilestonesCompleted(std::uint8_t mask);
} // namespace cpa::career
