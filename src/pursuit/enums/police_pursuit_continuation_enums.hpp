#pragma once

#include <cstdint>

namespace cpa {

enum class EPolicePursuitTransitionReason : std::uint8_t
{
    None,
    RaceCompleted,
    RaceExited
};

enum class EPolicePursuitContinuationState : std::uint8_t
{
    Inactive,
    Observed,
    Suspended,
    Resolving,
    JoinPending
};

}  // namespace cpa
