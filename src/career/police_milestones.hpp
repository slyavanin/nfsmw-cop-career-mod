#pragma once

#include "nfs/mw05/types.hpp"
#include "nfs/hud_widgets.hpp"

#include <cstddef>
#include <cstdint>

namespace cpa::career
{
bool InstallPoliceMilestones();
bool UpdateMilestonePursuit(native::IVehicle* vehicle, native::ISimable* simable, std::uint32_t now);
nfs::PursuitMilestoneDisplay MilestoneHud();
void NotifyMilestonesCompleted(std::uint8_t mask);
} // namespace cpa::career
