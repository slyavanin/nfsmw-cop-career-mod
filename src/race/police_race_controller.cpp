#include "race/police_race_controller.hpp"

namespace cpa
{
bool PoliceRaceController::SupportsMode(int raceMode)
{
    // Rework's pursuit-race switch applies to every native race event. The
    // previous Sprint/Circuit-only filter incorrectly routed Drag, Knockout,
    // Speedtrap and custom events through the FREEROAM manual prompt even while
    // GRaceStatus was actively racing.
    return raceMode >= 0;
}

PoliceRaceUpdate PoliceRaceController::Synchronize(
    native::GRaceParameters* eventIdentity,
    int raceMode,
    bool raceActive,
    const PoliceRaceRoster& roster,
    PoliceRacePursuitState pursuitState,
    std::uint32_t
)
{
    PoliceRaceUpdate update{};
    if (!raceActive || !eventIdentity || !SupportsMode(raceMode))
    {
        Reset();
        return update;
    }

    if (eventIdentity_ != eventIdentity || mode_ != raceMode || outcome_ == PoliceRaceOutcome::Inactive)
    {
        Reset();
        eventIdentity_ = eventIdentity;
        mode_ = raceMode;
        outcome_ = PoliceRaceOutcome::Running;
        update.started = true;
    }

    const int previousOpponents = opponentCount_;
    const int previousArrested = arrestedCount_;
    const int previousEscaped = escapedCount_;
    const int previousDisabled = disabledCount_;
    if (roster.opponents > opponentCount_)
    {
        opponentCount_ = roster.opponents;
    }
    arrestedCount_ = roster.arrested;
    escapedCount_ = roster.escaped;
    disabledCount_ = roster.disabledWithoutArrest;
    singleArrestObjective_ = roster.singleArrestObjective;
    update.objectiveChanged = previousOpponents != opponentCount_ || previousArrested != arrestedCount_ ||
                              previousEscaped != escapedCount_ || previousDisabled != disabledCount_;

    // AIPursuit owns InitialChase, BackupRequested, Cooldown, Busted and
    // Evaded. The race objective observes those states but never normalizes,
    // delays or terminates them. In particular, final results wait until the
    // native busted pursuit has completed its own participant teardown.
    const bool nativePursuitStillTerminating = pursuitState == PoliceRacePursuitState::Busted;

    if (outcome_ == PoliceRaceOutcome::Running)
    {
        if (opponentCount_ > 0 && arrestedCount_ >= opponentCount_ && escapedCount_ == 0 && disabledCount_ == 0)
        {
            outcome_ = PoliceRaceOutcome::VictoryPending;
        }
        else if (opponentCount_ > 0 && arrestedCount_ + escapedCount_ + disabledCount_ >= opponentCount_)
        {
            // Keep remaining suspects available for additional arrests.
            // In a regular sprint, an escape cannot revoke an earned win.
            outcome_ = singleArrestObjective_ && arrestedCount_ >= RequiredArrestCount()
                           ? PoliceRaceOutcome::VictoryPending
                           : PoliceRaceOutcome::FailurePending;
        }
    }

    if (!nativePursuitStillTerminating && outcome_ == PoliceRaceOutcome::VictoryPending)
    {
        update.finalizeVictory = true;
    }
    else if (!nativePursuitStillTerminating && outcome_ == PoliceRaceOutcome::FailurePending)
    {
        update.finalizeFailure = true;
    }
    return update;
}

void PoliceRaceController::Reset()
{
    eventIdentity_ = nullptr;
    mode_ = static_cast<int>(PoliceRaceMode::None);
    outcome_ = PoliceRaceOutcome::Inactive;
    opponentCount_ = 0;
    arrestedCount_ = 0;
    escapedCount_ = 0;
    disabledCount_ = 0;
    singleArrestObjective_ = false;
}

void PoliceRaceController::MarkFinalized()
{
    if (IsActive())
    {
        outcome_ = PoliceRaceOutcome::Finalized;
    }
}

bool PoliceRaceController::IsActive() const
{
    return outcome_ != PoliceRaceOutcome::Inactive;
}

bool PoliceRaceController::IsRunning() const
{
    return outcome_ == PoliceRaceOutcome::Running || outcome_ == PoliceRaceOutcome::VictoryPending || outcome_ ==
           PoliceRaceOutcome::FailurePending;
}

int PoliceRaceController::Mode() const
{
    return mode_;
}

PoliceRaceOutcome PoliceRaceController::Outcome() const
{
    return outcome_;
}

int PoliceRaceController::OpponentCount() const
{
    return opponentCount_;
}

int PoliceRaceController::ArrestedCount() const
{
    return arrestedCount_;
}

int PoliceRaceController::RequiredArrestCount() const
{
    return singleArrestObjective_ && opponentCount_ > 0 ? 1 : opponentCount_;
}
} // namespace cpa
