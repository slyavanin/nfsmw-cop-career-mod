#pragma once

#include <cstdint>

namespace cpa {

enum class PoliceRaceMode : int {
    None = -1,
    Sprint = 0,
    Circuit = 1,
    NativeOther = 2,
};

enum class PoliceRaceOutcome : std::uint8_t {
    Inactive,
    Running,
    VictoryPending,
    FailurePending,
    Finalized,
};

enum class PoliceRacePursuitState : std::uint8_t {
    None,
    Active,
    Cooldown,
    Busted,
    Evaded,
};

}  // namespace cpa
