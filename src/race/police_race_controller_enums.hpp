#pragma once

#include <cstdint>

namespace cpa
{
enum class PoliceRaceMode : int
{
    None = -1,
    Sprint = 0,
    Circuit = 1,
    // Fallback for an active event whose native type could not be read.
    // Do not alias Drag (native type 2).
    NativeOther = 0x7fffffff, };

enum class PoliceRaceOutcome : std::uint8_t
{
    Inactive,
    Running,
    VictoryPending,
    FailurePending,
    Finalized, };

enum class PoliceRacePursuitState : std::uint8_t
{
    None,
    Active,
    Cooldown,
    Busted,
    Evaded, };
} // namespace cpa
