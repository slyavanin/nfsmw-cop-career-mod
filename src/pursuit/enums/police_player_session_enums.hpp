#pragma once

#include <cstdint>

namespace cpa {

enum class PolicePursuitPhase : std::uint8_t {
    Patrol,
    Candidate,
    JoinPending,
    JoinFailed,
    Active,
    Cooldown,
    Finished,
};

}  // namespace cpa
