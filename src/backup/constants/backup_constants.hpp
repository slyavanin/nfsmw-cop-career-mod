#pragma once

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime {

constexpr int kPoliceRaceMinimumAiPolice = 3;
constexpr DWORD kBackupFallbackRetryMs = 1500;
constexpr int kBackupFallbackMaximumAttempts = 4;

}  // namespace cpa::runtime
