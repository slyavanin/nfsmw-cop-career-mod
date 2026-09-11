#pragma once

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime
{
constexpr int kMinimumTargetsForSwitch = 2;
constexpr DWORD kArrestedVehicleDespawnDelayMs = 60000u;
constexpr DWORD kRacePursuitRetryMs = 250u;
constexpr DWORD kMembershipDiagnosticIntervalMs = 4000u;
constexpr int kMaximumCampaignResultCount = 255;
constexpr DWORD kSpeedingTargetLostGraceMs = 1500;
constexpr float kCloseRangeDetectionMeters = 20.0f;
constexpr int kMaxActiveVehicleComponents = 128;
constexpr DWORD kBustedVehicleForceStopRefreshMs = 500;
constexpr DWORD kTargetSwitchRequestTimeoutMs = 3000;
constexpr DWORD kPursuitContinuationResolveTimeoutMs = 12000;
constexpr float kPursuitContinuationResolveRangeMeters = 350.0f;
constexpr std::uint32_t kStableFreeRoamTargetRefreshes = 2;
constexpr int kMaximumAutomaticallyAssignedCopsPerTarget = 2;

namespace mode_gate
{
constexpr int Ready = 0;
constexpr int Disabled = 1;
constexpr int CoreUnavailable = 2;
constexpr int PlayerUnavailable = 4;
constexpr int VehicleUnavailable = 5;
constexpr int NotPoliceVehicle = 6;
} // namespace mode_gate
} // namespace cpa::runtime
