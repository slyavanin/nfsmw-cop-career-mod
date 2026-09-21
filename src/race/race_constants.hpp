#pragma once

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime
{
constexpr DWORD kBossResultMessageDurationMs = 5000u;
constexpr DWORD kRaceDefeatMessageDurationMs = 3000u;
constexpr DWORD kFinishedVehicleDespawnDelayMs = 30000u;
constexpr int kMaxRaceEntries = 16;
} // namespace cpa::runtime
