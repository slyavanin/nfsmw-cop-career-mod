#pragma once

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime
{
constexpr DWORD kSoundRegistrationRetryMs = 1000u;
constexpr std::size_t kMaximumSfxComponents = 64;
constexpr int kNativeSirenOff = -1;
// Native AICopCar siren selection (416FF1..4170AE) alternates 0 and 1.
// Other CARSFX states are not ordinary pursuit tone variants.
constexpr int kNativeSirenAlternate = 0;
constexpr int kNativeSirenNormal = 1;
constexpr DWORD kLostVisualHandoffSuppressionMs = 5000;
} // namespace cpa::runtime
