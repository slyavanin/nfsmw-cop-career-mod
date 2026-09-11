#pragma once

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime {

constexpr DWORD kSoundRegistrationRetryMs = 1000u;
constexpr std::size_t kMaximumSfxComponents = 64;
constexpr int kNativeSirenOff = -1;
constexpr DWORD kLostVisualHandoffSuppressionMs = 5000;

}  // namespace cpa::runtime
