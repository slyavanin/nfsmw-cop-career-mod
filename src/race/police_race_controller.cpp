#include "race/police_race_controller.hpp"

namespace cpa {
namespace {

bool DeadlineReached(
    std::uint32_t startedAt,
    std::uint32_t duration,
    std::uint32_t now) {
    return startedAt != 0 &&
        static_cast<std::int32_t>(
            now - startedAt) >=
            static_cast<std::int32_t>(duration);
}

}  // namespace

bool PoliceRaceController::SupportsMode(int raceMode) {
    return raceMode ==
            static_cast<int>(PoliceRaceMode::Sprint) ||
        raceMode ==
            static_cast<int>(PoliceRaceMode::Circuit);
}

PoliceRaceUpdate PoliceRaceController::Synchronize(
    void* eventIdentity,
    int raceMode,
    bool raceActive,
    const PoliceRaceRoster& roster,
    PoliceRacePursuitState pursuitState,
    std::uint32_t now) {
    PoliceRaceUpdate update{};
    if (!raceActive || !eventIdentity ||
        !SupportsMode(raceMode)) {
        Reset();
        return update;
    }

    if (eventIdentity_ != eventIdentity ||
        mode_ != static_cast<PoliceRaceMode>(raceMode) ||
        outcome_ == PoliceRaceOutcome::Inactive) {
        Reset();
        eventIdentity_ = eventIdentity;
        mode_ = static_cast<PoliceRaceMode>(raceMode);
        outcome_ = PoliceRaceOutcome::Running;
        update.started = true;
    }

    const int previousOpponents = opponentCount_;
    const int previousArrested = arrestedCount_;
    const int previousEscaped = escapedCount_;
    const int previousDisabled = disabledCount_;
    if (roster.opponents > opponentCount_) {
        opponentCount_ = roster.opponents;
    }
    arrestedCount_ = roster.arrested;
    escapedCount_ = roster.escaped;
    disabledCount_ = roster.disabledWithoutArrest;
    update.objectiveChanged =
        previousOpponents != opponentCount_ ||
        previousArrested != arrestedCount_ ||
        previousEscaped != escapedCount_ ||
        previousDisabled != disabledCount_;

    // Search is not a valid terminal state for the police objective. During
    // Sprint and Circuit the pursuit layer keeps an unfinished racer in
    // InitialChase; normalize a late native Cooldown/Evaded observation as a
    // second line of defence. Only a finish-line roster transition may count
    // that racer as escaped.
    if (pursuitState == PoliceRacePursuitState::Cooldown ||
        pursuitState == PoliceRacePursuitState::Evaded) {
        pursuitState = PoliceRacePursuitState::Active;
    }

    const bool observedTerminal =
        pursuitState == PoliceRacePursuitState::Busted;
    if (observedTerminal) {
        pursuitState_ = pursuitState;
        if (terminalPursuitSince_ == 0) {
            terminalPursuitSince_ = now ? now : 1u;
        }
    } else if (
        terminalPursuitSince_ == 0 ||
        DeadlineReached(
            terminalPursuitSince_,
            kTerminalRadioHoldMs, now)) {
        pursuitState_ = pursuitState;
    }

    const bool terminalOutcomePending =
        terminalPursuitSince_ != 0;
    if (terminalOutcomePending) {
        update.detachCompletedPursuit =
            DeadlineReached(
                terminalPursuitSince_,
                kTerminalRadioHoldMs, now);
    }
    if (update.detachCompletedPursuit &&
        !observedTerminal) {
        terminalPursuitSince_ = 0;
    }

    if (outcome_ == PoliceRaceOutcome::Running) {
        if (opponentCount_ > 0 &&
            arrestedCount_ >= opponentCount_) {
            outcome_ =
                PoliceRaceOutcome::VictoryPending;
        } else if (
            opponentCount_ > 0 &&
            arrestedCount_ +
                    escapedCount_ +
                    disabledCount_ >=
                opponentCount_) {
            // A racer that crosses the finish line is no longer a valid
            // pursuit target, but the police objective continues for the
            // remaining racers. Resolve the race as a defeat only after no
            // arrestable opponent remains.
            outcome_ =
                PoliceRaceOutcome::FailurePending;
        }
    }

    const bool terminalSpeechComplete =
        !terminalOutcomePending ||
        update.detachCompletedPursuit;
    if (terminalSpeechComplete &&
        outcome_ == PoliceRaceOutcome::VictoryPending) {
        update.finalizeVictory = true;
    } else if (
        terminalSpeechComplete &&
        outcome_ == PoliceRaceOutcome::FailurePending) {
        update.finalizeFailure = true;
    }
    return update;
}

void PoliceRaceController::Reset() {
    eventIdentity_ = nullptr;
    mode_ = PoliceRaceMode::None;
    outcome_ = PoliceRaceOutcome::Inactive;
    opponentCount_ = 0;
    arrestedCount_ = 0;
    escapedCount_ = 0;
    disabledCount_ = 0;
    terminalPursuitSince_ = 0;
    pursuitState_ = PoliceRacePursuitState::None;
}

void PoliceRaceController::MarkFinalized() {
    if (IsActive()) {
        outcome_ = PoliceRaceOutcome::Finalized;
    }
}

bool PoliceRaceController::IsActive() const {
    return outcome_ != PoliceRaceOutcome::Inactive;
}

bool PoliceRaceController::IsRunning() const {
    return outcome_ == PoliceRaceOutcome::Running ||
        outcome_ == PoliceRaceOutcome::VictoryPending ||
        outcome_ == PoliceRaceOutcome::FailurePending;
}

PoliceRaceMode PoliceRaceController::Mode() const {
    return mode_;
}

PoliceRaceOutcome PoliceRaceController::Outcome() const {
    return outcome_;
}

int PoliceRaceController::OpponentCount() const {
    return opponentCount_;
}

int PoliceRaceController::ArrestedCount() const {
    return arrestedCount_;
}

}  // namespace cpa
