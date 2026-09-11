#pragma once

#include <windows.h>
#include <cstdint>

namespace cpa::runtime {

constexpr int kNativeSirenOff = -1;
constexpr DWORD kSpeedingTargetLostGraceMs = 1500;
constexpr float kCloseRangeDetectionMeters = 20.0f;
constexpr float kKilometersPerHourPerMeterPerSecond = 3.6f;
constexpr int kMaxRaceEntries = 16;
constexpr int kMaxActiveVehicleComponents = 128;
constexpr DWORD kPursuitJoinFailureHudMs = 2500;
constexpr DWORD kPursuitTelemetryRefreshMs = 2000;
constexpr int kPoliceRaceMinimumAiPolice = 3;
constexpr DWORD kBustedVehicleForceStopRefreshMs = 500;
constexpr DWORD kTargetSwitchRequestTimeoutMs = 3000;
constexpr DWORD kLostVisualHandoffSuppressionMs = 5000;
constexpr DWORD kBackupFallbackRetryMs = 1500;
constexpr int kBackupFallbackMaximumAttempts = 4;
constexpr DWORD kPursuitContinuationResolveTimeoutMs = 12000;
constexpr float kPursuitContinuationResolveRangeMeters = 350.0f;
constexpr std::uint32_t kStableFreeRoamTargetRefreshes = 2;
constexpr int kMaximumAutomaticallyAssignedCopsPerTarget = 2;

}  // namespace cpa::runtime
