#pragma once

#include <cstddef>

#include <windows.h>
#include <cstdint>

namespace cpa::runtime {

constexpr float kDiagnosticDecimetersPerMeter = 10.0f;
constexpr float kDiagnosticDecelerationScale = 10.0f;
constexpr float kDiagnosticFractionScale = 1000.0f;
constexpr int kMinimumTargetsForSwitch = 2;

namespace mode_gate {
constexpr int Ready = 0;
constexpr int Disabled = 1;
constexpr int CoreUnavailable = 2;
constexpr int PlayerUnavailable = 4;
constexpr int VehicleUnavailable = 5;
constexpr int NotPoliceVehicle = 6;
}

constexpr DWORD kArrestedVehicleDespawnDelayMs = 60000u;
constexpr DWORD kRaceDefeatMessageDurationMs = 3000u;
constexpr DWORD kRacePursuitRetryMs = 250u;
constexpr DWORD kSoundRegistrationRetryMs = 1000u;
constexpr DWORD kMembershipDiagnosticIntervalMs = 4000u;
constexpr DWORD kMinimapDiagnosticIntervalMs = 2000;
constexpr DWORD kInitializationDelayMs = 2000;
constexpr std::size_t kMaximumSfxComponents = 64;
constexpr unsigned kKeyNameScanCodeShift = 16;
constexpr int kMaximumCampaignResultCount = 255;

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
