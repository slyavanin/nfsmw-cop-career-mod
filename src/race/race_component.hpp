#pragma once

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
    void* RaceParameters();
    bool PoliceArrestRaceActive();
    bool PoliceRaceFeaturesEnabled();
    bool IsResolvedRaceOpponent(void* racerSimable);
    bool RacerInfoAllowsTarget(void* simable);
    void ShowPendingPostRaceResults(CHudWidgetArray& hud);
    bool UpdatePoliceRaceObjective(void* playerVehicle, void* playerSimable, DWORD now);
    void OnKnockoutRacer(void* racerSimable);
    int OnNotifyRaceFinished(void* racerSimable);

private:
    int CurrentRaceType();
    bool IsRaceOpponent(void* racerSimable, void* playerSimable);
    PoliceRaceRoster ReadPoliceRaceRoster(void* playerSimable);
    void FinalizePoliceRace(void* playerSimable, bool victory);
    void ResolveLastKnockoutRacer(void* playerSimable);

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
