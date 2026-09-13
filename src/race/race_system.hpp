#pragma once

#include "nfs/race_status.hpp"
#include "nfs/activity.hpp"

#include "nfs/mw05/types.hpp"

#include "nfs/hud_widgets.hpp"
#include "race/police_race.hpp"
#include "race/police_race_controller.hpp"
#include "race/types/race_state.hpp"

#include "race/constants/race_constants.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime
{
using nfs::CHudWidgetArray;

// Owns police race completion and the event-scoped, deferred results state.
class CRaceSystem final
{
public:
    CRaceSystem() = default;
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
    void UpdateFinishedVehicles(DWORD now);
    bool IsStoppedFinishedVehicle(native::IVehicle* vehicle) const;

private:
    int CurrentRaceType();
    bool IsRaceOpponent(native::ISimable* racerSimable, native::ISimable* playerSimable);
    PoliceRaceRoster ReadPoliceRaceRoster(native::ISimable* playerSimable);
    void FinalizePoliceRace(native::ISimable* playerSimable, bool victory);
    void ResolveLastKnockoutRacer(native::ISimable* playerSimable);

    struct FinishedVehicle
    {
        native::ISimable* simable = nullptr;
        native::IVehicle* vehicle = nullptr;
        std::uint32_t worldGeneration = 0;
        DWORD finishedAt = 0;
        bool despawnRequested = false;
    };

    bool IsCurrentFinishedVehicle(const FinishedVehicle& entry) const;
    void StopFinishedVehicle(native::ISimable* simable);
    std::array<FinishedVehicle, kMaxRaceEntries> m_finishedVehicles{};

    CPoliceRace m_race;
    RaceState m_raceState;
};
} // namespace cpa::runtime
