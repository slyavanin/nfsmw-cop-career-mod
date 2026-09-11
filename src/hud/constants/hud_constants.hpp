#pragma once

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime {

constexpr DWORD kMinimapDiagnosticIntervalMs = 2000;
constexpr unsigned kKeyNameScanCodeShift = 16;
constexpr DWORD kPursuitJoinFailureHudMs = 2500;
constexpr DWORD kPursuitTelemetryRefreshMs = 2000;

}  // namespace cpa::runtime
