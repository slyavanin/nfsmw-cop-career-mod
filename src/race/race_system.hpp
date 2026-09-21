#pragma once
#include "core/listeners.hpp"
#include "race/race_listener.hpp"
#include "world/world_listener.hpp"

#include "race/race_status.hpp"
#include "world/activity.hpp"

#include "platform/mw05/types.hpp"

#include "hud/hud_widgets.hpp"
#include "race/police_race.hpp"
#include "race/police_objective_settings.hpp"
#include "race/police_race_controller.hpp"
#include "race/race_state.hpp"
#include "world/world_vehicle_ref.hpp"

#include "race/race_constants.hpp"

#include <array>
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

public:
    CRaceSystem() = default;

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

    nfs::GRaceStatusView GetStatus() const;

    nfs::GRaceStatusView GetStatus(native::GRaceStatus* object) const
    {
        return nfs::GRaceStatusView(object);
    }

    nfs::GRaceParametersView GetParameters(native::GRaceParameters* object) const
    {
        return nfs::GRaceParametersView(object);
    }

    nfs::GActivityView GetActivity(std::uint32_t key) const
    {
        return nfs::GActivityView(key);
    }

    bool RaceIsActive();
    PoliceObjectiveSettings CurrentObjective() const;
    bool UsesStandardRacerRules() const;
    native::GRaceParameters* RaceParameters();
    bool PoliceArrestRaceActive();
    bool PoliceRaceFeaturesEnabled();
    bool IsResolvedRaceOpponent(native::ISimable* racerSimable);
    bool RacerInfoAllowsTarget(native::ISimable* simable);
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
    int CurrentRaceType();
    bool IsRaceOpponent(native::ISimable* racerSimable, native::ISimable* playerSimable);
    PoliceRaceRoster ReadPoliceRaceRoster(native::ISimable* playerSimable);
    void FinalizePoliceRace(native::ISimable* playerSimable, bool victory);
    void ResolveLastKnockoutRacer(native::ISimable* playerSimable);

    struct FinishedVehicle
    {
        WorldVehicleRef reference;
        DWORD finishedAt = 0;
        bool despawnRequested = false;
    };

    bool IsCurrentFinishedVehicle(const FinishedVehicle& entry) const;
    void StopFinishedVehicle(native::ISimable* simable);
    std::array<FinishedVehicle, kMaxRaceEntries> m_finishedVehicles{};

    native::GRaceParameters* m_observedRaceEvent = nullptr;
    bool m_observedRacing = false;

    CPoliceRace m_race;
    RaceState m_raceState;
};
} // namespace cpa::runtime
