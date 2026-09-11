#pragma once

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime {

constexpr float kDiagnosticDecimetersPerMeter = 10.0f;
constexpr float kDiagnosticDecelerationScale = 10.0f;
constexpr float kDiagnosticFractionScale = 1000.0f;
constexpr float kKilometersPerHourPerMeterPerSecond = 3.6f;

}  // namespace cpa::runtime
