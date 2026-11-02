#pragma once

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Hud/HudWidgets.h>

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
