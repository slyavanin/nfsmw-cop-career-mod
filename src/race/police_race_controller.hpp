#pragma once

#include "platform/mw05/types.hpp"

#include "race/police_race_types.hpp"

#include "race/police_race_controller_enums.hpp"

#include <cstdint>

namespace cpa
{
// Owns only the rules of the police race. Native GRaceStatus, AIPursuit and
// PlayerCar lifetimes remain in the plugin, so no game pointer is dereferenced
// here and the state machine can be tested independently.
class PoliceRaceController final
{
public:
    static bool SupportsMode(int raceMode);

    PoliceRaceUpdate Synchronize(
        native::GRaceParameters* eventIdentity,
        int raceMode,
        bool raceActive,
        const PoliceRaceRoster& roster,
        PoliceRacePursuitState pursuitState,
        std::uint32_t now
    );

    void Reset();
    void MarkFinalized();

    bool IsActive() const;
    bool IsRunning() const;
    int GetMode() const;
    PoliceRaceOutcome GetOutcome() const;
    int GetOpponentCount() const;
    int GetArrestedCount() const;
    int GetRequiredArrestCount() const;

private:
    native::GRaceParameters* m_eventIdentity = nullptr;
    int m_mode = static_cast<int>(PoliceRaceMode::None);
    PoliceRaceOutcome m_outcome = PoliceRaceOutcome::Inactive;
    int m_opponentCount = 0;
    int m_arrestedCount = 0;
    int m_escapedCount = 0;
    int m_disabledCount = 0;
    int m_requiredArrests = 0;
};
} // namespace cpa
