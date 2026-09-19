#pragma once

#include "nfs/mw05/types.hpp"

#include "race/types/police_race_types.hpp"

#include "race/enums/police_race_controller_enums.hpp"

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
    int Mode() const;
    PoliceRaceOutcome Outcome() const;
    int OpponentCount() const;
    int ArrestedCount() const;
    int RequiredArrestCount() const;

private:
    native::GRaceParameters* eventIdentity_ = nullptr;
    int mode_ = static_cast<int>(PoliceRaceMode::None);
    PoliceRaceOutcome outcome_ = PoliceRaceOutcome::Inactive;
    int opponentCount_ = 0;
    int arrestedCount_ = 0;
    int escapedCount_ = 0;
    int disabledCount_ = 0;
    bool singleArrestObjective_ = false;
};
} // namespace cpa
