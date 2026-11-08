#include "platform/sdk.hpp"
#include "race/police_race_controller.hpp"
#include <algorithm>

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

    if (m_eventIdentity != eventIdentity || m_mode != raceMode || m_outcome == PoliceRaceOutcome::Inactive)
    {
        Reset();
        m_eventIdentity = eventIdentity;
        m_mode = raceMode;
        m_outcome = PoliceRaceOutcome::Running;
        update.started = true;
    }

    const int previousOpponents = m_opponentCount;
    const int previousArrested = m_arrestedCount;
    const int previousEscaped = m_escapedCount;
    const int previousDisabled = m_disabledCount;
    if (roster.opponents > m_opponentCount)
    {
        m_opponentCount = roster.opponents;
    }
    m_arrestedCount = roster.arrested;
    m_escapedCount = roster.escaped;
    m_disabledCount = roster.disabledWithoutArrest;
    m_requiredArrests = roster.requiredArrests;
    update.objectiveChanged = previousOpponents != m_opponentCount || previousArrested != m_arrestedCount ||
                              previousEscaped != m_escapedCount || previousDisabled != m_disabledCount;

    // AIPursuit owns InitialChase, BackupRequested, Cooldown, Busted and
    // Evaded. The race objective observes those states but never normalizes,
    // delays or terminates them. In particular, final results wait until the
    // native busted pursuit has completed its own participant teardown.
    const bool nativePursuitStillTerminating = pursuitState == PoliceRacePursuitState::Busted;

    if (m_outcome == PoliceRaceOutcome::Running)
    {
        if (m_opponentCount > 0 && m_arrestedCount >= m_opponentCount && m_escapedCount == 0 && m_disabledCount == 0)
        {
            m_outcome = PoliceRaceOutcome::VictoryPending;
        }
        else if (m_opponentCount > 0 && m_arrestedCount + m_escapedCount + m_disabledCount >= m_opponentCount)
        {
            // Keep remaining suspects available for additional arrests.
            // Escapes cannot revoke a fulfilled arrest quota.
            m_outcome = m_arrestedCount >= GetRequiredArrestCount()
                            ? PoliceRaceOutcome::VictoryPending
                            : PoliceRaceOutcome::FailurePending;
        }
    }

    if (!nativePursuitStillTerminating && m_outcome == PoliceRaceOutcome::VictoryPending)
    {
        update.finalizeVictory = true;
    }
    else if (!nativePursuitStillTerminating && m_outcome == PoliceRaceOutcome::FailurePending)
    {
        update.finalizeFailure = true;
    }
    return update;
}

void PoliceRaceController::Reset()
{
    m_eventIdentity = nullptr;
    m_mode = static_cast<int>(PoliceRaceMode::None);
    m_outcome = PoliceRaceOutcome::Inactive;
    m_opponentCount = 0;
    m_arrestedCount = 0;
    m_escapedCount = 0;
    m_disabledCount = 0;
    m_requiredArrests = 0;
}

void PoliceRaceController::MarkFinalized()
{
    if (IsActive())
    {
        m_outcome = PoliceRaceOutcome::Finalized;
    }
}

bool PoliceRaceController::IsActive() const
{
    return m_outcome != PoliceRaceOutcome::Inactive;
}

bool PoliceRaceController::IsRunning() const
{
    return m_outcome == PoliceRaceOutcome::Running || m_outcome == PoliceRaceOutcome::VictoryPending || m_outcome ==
           PoliceRaceOutcome::FailurePending;
}

int PoliceRaceController::GetMode() const
{
    return m_mode;
}

PoliceRaceOutcome PoliceRaceController::GetOutcome() const
{
    return m_outcome;
}

int PoliceRaceController::GetOpponentCount() const
{
    return m_opponentCount;
}

int PoliceRaceController::GetArrestedCount() const
{
    return m_arrestedCount;
}

int PoliceRaceController::GetRequiredArrestCount() const
{
    return m_requiredArrests > 0 ? std::min(m_requiredArrests, m_opponentCount) : m_opponentCount;
}
} // namespace cpa
