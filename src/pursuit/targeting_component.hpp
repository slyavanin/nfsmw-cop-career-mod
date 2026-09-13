#pragma once

#include "nfs/mw05/types.hpp"

#include "core/vector3.hpp"
#include "nfs/freeroam_racers.hpp"
#include "nfs/mw05/native.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/racer_heat_controller.hpp"
#include "pursuit/types/pursuit_target.hpp"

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
using PursuitTargetContext = PursuitTarget;

class AudioComponent;
class HudComponent;
class PursuitComponent;
class RaceComponent;

// Resolves and selects suspects and reconciles police targets with the live world.
class TargetingComponent final
{
public:
    TargetingComponent(
        void (*log)(const char*),
        const SPoliceConfiguration& config,
        const SPoliceHookState& hooks,
        AudioComponent& audio,
        HudComponent& hud,
        PursuitComponent& pursuit,
        RaceComponent& race
    );
    TargetingComponent(const TargetingComponent&) = delete;
    TargetingComponent& operator=(const TargetingComponent&) = delete;

    nfs::CFreeroamRacers& FreeroamRacers()
    {
        return m_freeroamRacers;
    }

    const nfs::CFreeroamRacers& FreeroamRacers() const
    {
        return m_freeroamRacers;
    }

    CRacerHeatController& RacerHeat()
    {
        return m_racerHeat;
    }

    const CRacerHeatController& RacerHeat() const
    {
        return m_racerHeat;
    }

    bool IsRacerDetected(native::IVehicle* playerVehicle, const PursuitTargetContext& target);
    void UpdatePlayerPursuitObservation(native::IVehicle* playerVehicle, DWORD now);
    bool DispatchNativeCopToSpeedingRacer(native::IVehicle* playerVehicle, native::ISimable* playerSimable, PursuitTargetContext& offender);
    void UpdateSpeedingRacerDetection(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now);
    PursuitTargetContext* FindPursuitTarget(native::ISimable* simable);
    bool IsUsableRacer(native::ISimable* wantedSimable);
    void ObservePoliceRacePursuitContinuation();
    bool SuspendPoliceRacePursuit(EPolicePursuitTransitionReason reason, DWORD now);
    bool UpdateContinuedPursuit(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now);
    bool IsSelectablePursuitTarget(const PursuitTargetContext& target, bool policeRace);
    void RestorePreviousPursuitTarget(native::IVehicle* playerVehicle, native::ISimable* playerSimable, native::ISimable* previousTarget, bool policeRace);
    void UpdatePursuitTargetSelection(native::IVehicle* playerVehicle, native::ISimable* playerSimable, bool policeRace, DWORD now);
    void RefreshPursuitTargets(native::IVehicle* playerVehicle, native::ISimable* playerSimable);
    native::ISimable* SelectStableRacer(native::IVehicle* playerVehicle);
    bool IsTargetPresentInCurrentComponents(const PursuitTargetContext& target);
    bool IsCurrentWorldTarget(const PursuitTargetContext& target, bool requireStable = true);
    void RefreshFreeRoamTargets(native::IVehicle* playerVehicle, native::ISimable* playerSimable);
    void SynchronizeRacerHeat();
    PursuitTargetContext* SelectBalancedTarget(native::IVehicle* copVehicle, bool actionableViolationOnly = false);
    void RefreshNativePursuitState();
    void RetargetAllCops(native::IVehicle* playerVehicle, native::ISimable* playerSimable, native::ISimable* racer);

private:
    native::IPursuit* ResolveExistingPursuitForTarget(PursuitTargetContext& offender);
    bool JoinExistingPursuitTarget(native::IVehicle* playerVehicle, native::ISimable* playerSimable, PursuitTargetContext& offender, DWORD now);
    PursuitTargetContext* ResolveContinuedPursuitTarget();
    PursuitTargetContext* SelectNextPursuitTarget(bool policeRace);
    const PursuitTargetContext* PreviousTarget(native::ISimable* simable, native::IVehicle* vehicle, std::uint32_t worldGeneration);
    bool VehicleCanBePursued(native::IVehicle* vehicle);
    bool IsPoliceVehicle(native::IVehicle* vehicle, native::IVehicleAI* ai);
    void AssignCopGoal(native::IVehicleAI* ai, PursuitTargetContext* target);
    void RepairCopTargets(native::ISimable* playerSimable);

    void (*m_log)(const char*);
    const SPoliceConfiguration& m_config;
    const SPoliceHookState& m_hooks;
    AudioComponent& m_audioComponent;
    HudComponent& m_hudComponent;
    PursuitComponent& m_pursuitComponent;
    RaceComponent& m_raceComponent;

    nfs::CFreeroamRacers m_freeroamRacers;
    CRacerHeatController m_racerHeat;
};
} // namespace cpa::runtime
