#pragma once

namespace cpa::settings_constant
{
inline constexpr int DefaultRetargetIntervalMs = 250;
inline constexpr int MinimumRetargetIntervalMs = 50;
inline constexpr int DefaultSpeedLimitKph = 80;
inline constexpr int DefaultDetectionRangeMeters = 140;
inline constexpr int MinimumDetectionRangeMeters = 10;
inline constexpr int DefaultFieldOfViewDegrees = 120;
inline constexpr int MinimumFieldOfViewDegrees = 10;
inline constexpr int MaximumFieldOfViewDegrees = 360;
inline constexpr int DefaultConfirmationMs = 500;
inline constexpr int DefaultRequestCooldownMs = 2000;
inline constexpr int MinimumRequestCooldownMs = 250;
inline constexpr int MaximumSirenState = 3;
inline constexpr int DefaultSirenVolumePercent = 100;
inline constexpr int InitialSirenVolumePercent = 40;
inline constexpr int MaximumVolumePercent = 100;
inline constexpr int DefaultBullhornRangeMeters = 45;
inline constexpr int MinimumBullhornRangeMeters = 10;
inline constexpr int DefaultBullhornInitialDelayMs = 6000;
inline constexpr int DefaultBullhornRepeatIntervalMs = 15000;
inline constexpr int MinimumBullhornRepeatIntervalMs = 3000;
inline constexpr int DefaultMinimumHeatLevel = 1;
inline constexpr int MaximumHeatLevel = 10;
inline constexpr int DefaultMaximumHeatLevel = 5;
inline constexpr int DefaultBackupArrivalSeconds = 90;
inline constexpr int MinimumBackupArrivalSeconds = 90;
inline constexpr int MaximumBackupArrivalSeconds = 150;
inline constexpr int MillisecondsPerSecond = 1000;
inline constexpr int MaximumFunctionKeyNumber = 24;
inline constexpr int MaximumVirtualKey = 255;
inline constexpr int DecimalRadix = 10;
inline constexpr int HexadecimalRadix = 16;
inline constexpr int HexadecimalPrefixLength = 2;
inline constexpr float KilometersPerHourPerMeterPerSecond = 3.6f;
inline constexpr float DegreesPerHalfTurn = 180.0f;
inline constexpr float DefaultFieldOfViewCosine = 0.5f;
} // namespace cpa::settings_constant
