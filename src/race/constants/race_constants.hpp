#pragma once

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime {

constexpr DWORD kRaceDefeatMessageDurationMs = 3000u;
constexpr int kMaxRaceEntries = 16;

}  // namespace cpa::runtime
