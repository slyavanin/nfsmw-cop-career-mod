#pragma once

#include <cstdint>

namespace cpa {

enum class PoliceRaceMode : int {
    None = -1,
    Sprint = 0,
    Circuit = 1,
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

struct PoliceRaceRoster {
    int opponents = 0;
    int arrested = 0;
    int escaped = 0;
    int disabledWithoutArrest = 0;
};

struct PoliceRaceUpdate {
    bool started = false;
    bool objectiveChanged = false;
    bool detachCompletedPursuit = false;
    bool finalizeVictory = false;
    bool finalizeFailure = false;
};

// Owns only the rules of the police race. Native GRaceStatus, AIPursuit and
// PlayerCar lifetimes remain in the plugin, so no game pointer is dereferenced
// here and the state machine can be tested independently.
class PoliceRaceController final {
public:
    static bool SupportsMode(int raceMode);

    PoliceRaceUpdate Synchronize(
        void* eventIdentity,
        int raceMode,
        bool raceActive,
        const PoliceRaceRoster& roster,
        PoliceRacePursuitState pursuitState,
        std::uint32_t now);

    void Reset();
    void MarkFinalized();

    bool IsActive() const;
    bool IsRunning() const;
    PoliceRaceMode Mode() const;
    PoliceRaceOutcome Outcome() const;
    int OpponentCount() const;
    int ArrestedCount() const;

private:
    static constexpr std::uint32_t kTerminalRadioHoldMs = 3750u;

    void* eventIdentity_ = nullptr;
    PoliceRaceMode mode_ = PoliceRaceMode::None;
    PoliceRaceOutcome outcome_ = PoliceRaceOutcome::Inactive;
    int opponentCount_ = 0;
    int arrestedCount_ = 0;
    int escapedCount_ = 0;
    int disabledCount_ = 0;
    std::uint32_t terminalPursuitSince_ = 0;
    PoliceRacePursuitState pursuitState_ =
        PoliceRacePursuitState::None;
};

}  // namespace cpa
