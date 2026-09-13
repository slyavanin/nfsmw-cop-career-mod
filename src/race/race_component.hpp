#pragma once

#include "nfs/mw05/types.hpp"

#include "nfs/hud_widgets.hpp"
#include "race/police_race.hpp"
#include "race/police_race_controller.hpp"
#include "race/types/race_state.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa
{
struct SPoliceConfiguration;
struct SPoliceHookState;
} // namespace cpa

namespace cpa::runtime
{
using nfs::CHudWidgetArray;

class AudioComponent;
class CareerComponent;
class PursuitComponent;
class TargetingComponent;

// Owns police race completion and the event-scoped, deferred results state.
class RaceComponent final
{
public:
    RaceComponent(
        void (*log)(const char*),
        const SPoliceConfiguration& config,
        const SPoliceHookState& hooks,
        AudioComponent& audio,
        CareerComponent& career,
        PursuitComponent& pursuit,
        TargetingComponent& targeting
    );
    RaceComponent(const RaceComponent&) = delete;
    RaceComponent& operator=(const RaceComponent&) = delete;

    CPoliceRace& Race()
    {
        return m_race;
    }

    const CPoliceRace& Race() const
    {
        return m_race;
    }

    RaceState& State()
    {
        return m_raceState;
    }

    const RaceState& State() const
    {
        return m_raceState;
    }

    bool RaceIsActive();
    native::GRaceParameters* RaceParameters();
    bool PoliceArrestRaceActive();
    bool PoliceRaceFeaturesEnabled();
    bool IsResolvedRaceOpponent(native::ISimable* racerSimable);
    bool RacerInfoAllowsTarget(native::ISimable* simable);
    void ShowPendingPostRaceResults(CHudWidgetArray& hud);
    bool UpdatePoliceRaceObjective(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now);
    void OnKnockoutRacer(native::ISimable* racerSimable);
    int OnNotifyRaceFinished(native::ISimable* racerSimable);

private:
    int CurrentRaceType();
    bool IsRaceOpponent(native::ISimable* racerSimable, native::ISimable* playerSimable);
    PoliceRaceRoster ReadPoliceRaceRoster(native::ISimable* playerSimable);
    void FinalizePoliceRace(native::ISimable* playerSimable, bool victory);
    void ResolveLastKnockoutRacer(native::ISimable* playerSimable);

    void (*m_log)(const char*);
    const SPoliceConfiguration& m_config;
    const SPoliceHookState& m_hooks;
    AudioComponent& m_audioComponent;
    CareerComponent& m_careerComponent;
    PursuitComponent& m_pursuitComponent;
    TargetingComponent& m_targetingComponent;

    CPoliceRace m_race;
    RaceState m_raceState;
};
} // namespace cpa::runtime
