#pragma once
#include "core/listeners.hpp"
#include "race/race_listener.hpp"
#include "race/frontend/quick_race_options.hpp"
#include "world/world_listener.hpp"

#include <NFSMODSDK/Game.MW05/Race/RaceStatus.h>
#include <NFSMODSDK/Game.MW05/World/Activity.h>

#include "platform/sdk.hpp"

#include <NFSMODSDK/Game.MW05/Hud/HudWidgets.h>
#include "race/police_race.hpp"
#include "race/police_objective_settings.hpp"
#include "race/police_race_controller.hpp"
#include "race/race_state.hpp"
#include "race/race_results_presentation.hpp"
#include "race/finished_race_vehicles.hpp"

#include "race/race_constants.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime
{
using nfs::CHudWidgetArray;

// Owns police race completion and the event-scoped, deferred results state.
class CRaceSystem final : public IWorldListener
{
    Listeners<IRaceListener> m_listeners;
    nfs::CQuickRaceOptions m_quickRaceOptions;

public:
    CRaceSystem() = default;
    bool InstallQuickRaceRoleOption();

    void AddListener(IRaceListener* listener)
    {
        m_listeners.AddListener(listener);
    }

    void RemoveListener(IRaceListener* listener)
    {
        m_listeners.RemoveListener(listener);
    }

    void OnWorldGenerationChanged(std::uint32_t previous, std::uint32_t) override
    {
        if (previous)
        {
            OnWorldUnloading();
        }
    }

    void OnRacerBustedUpdateRanks(native::GRaceStatus* nativeStatus);
    CRaceSystem(const CRaceSystem&) = delete;
    CRaceSystem& operator=(const CRaceSystem&) = delete;

    const CPoliceRace& GetRace() const
    {
        return m_race;
    }

    bool RecordArrestedOpponent(native::GRaceParameters* event, native::ISimable* racer)
    {
        return m_race.AddArrestedOpponent(event, racer);
    }

    void ResetObjective()
    {
        m_race.Reset();
    }

    bool IsGameplayReady() const;
    void SynchronizeGameplayReadiness();
    bool HasPendingResults() const;

    nfs::GRaceStatus GetStatus() const;

    nfs::GRaceStatus GetStatus(native::GRaceStatus* object) const
    {
        return nfs::GRaceStatus(object);
    }

    nfs::GRaceParameters GetParameters(native::GRaceParameters* object) const
    {
        return nfs::GRaceParameters(object);
    }

    nfs::GActivity GetActivity(std::uint32_t key) const
    {
        return nfs::GActivity(key);
    }

    bool IsRaceActive();
    PoliceObjectiveSettings GetCurrentObjective() const;
    bool UsesStandardRacerRules() const;
    native::GRaceParameters* GetRaceParameters();
    bool IsPoliceArrestRaceActive();
    bool ArePoliceRaceFeaturesEnabled();
    bool IsResolvedRaceOpponent(native::ISimable* racerSimable);
    bool DoesRacerInfoAllowTarget(native::ISimable* simable);
    void ShowPendingPostRaceResults(CHudWidgetArray& hud);
    bool UpdatePoliceRaceObjective(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now);
    void OnKnockoutRacer(native::ISimable* racerSimable);
    int OnNotifyRaceFinished(native::ISimable* racerSimable);
    void ClearFinishedVehicles();
    void OnWorldUnloading();
    void SynchronizeRaceLifecycle();
    void UpdateFinishedVehicles(DWORD now);
    bool IsStoppedFinishedVehicle(native::IVehicle* vehicle) const;

private:
    bool UpdateRaceArrestObjective(
        native::IVehicle* playerVehicle,
        native::ISimable* playerSimable,
        DWORD now,
        int raceMode
    );
    bool UpdateSprintRace(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now, int raceMode);
    bool UpdateCircuitRace(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now, int raceMode);
    bool UpdateDragRace(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now, int raceMode);
    bool UpdateKnockoutRace(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now, int raceMode);
    bool UpdateTollboothRace(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now, int raceMode);
    bool UpdateSpeedtrapRace(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now, int raceMode);
    bool UpdateCheckpointRace(
        native::IVehicle* playerVehicle,
        native::ISimable* playerSimable,
        DWORD now,
        int raceMode
    );
    bool UpdateCashGrabRace(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now, int raceMode);
    bool UpdateChallengeRace(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now, int raceMode);
    bool UpdateJumpToSpeedtrapRace(
        native::IVehicle* playerVehicle,
        native::ISimable* playerSimable,
        DWORD now,
        int raceMode
    );
    bool UpdateJumpToMilestoneRace(
        native::IVehicle* playerVehicle,
        native::ISimable* playerSimable,
        DWORD now,
        int raceMode
    );
    bool UpdateNativeOtherRace(
        native::IVehicle* playerVehicle,
        native::ISimable* playerSimable,
        DWORD now,
        int raceMode
    );
    int GetCurrentRaceType();
    bool IsRaceOpponent(native::ISimable* racerSimable, native::ISimable* playerSimable);
    PoliceRaceRoster ReadPoliceRaceRoster(native::ISimable* playerSimable);

    struct RaceResultPublication
    {
        int arrested = 0;
        int finished = 0;
    };

    RaceResultPublication PublishResolvedOpponents(const nfs::GRaceStatus& race, native::ISimable* playerSimable);
    void CommitCareerResult(const nfs::GRaceStatus& race, bool victory);
    void FinalizePoliceRace(native::ISimable* playerSimable, bool victory);
    void ResolveLastKnockoutRacer(native::ISimable* playerSimable);

    void StopFinishedVehicle(native::ISimable* simable);
    FinishedRaceVehicles m_finishedVehicles;

    native::GRaceParameters* m_observedRaceEvent = nullptr;
    bool m_observedRacing = false;

    CPoliceRace m_race;
};
} // namespace cpa::runtime
