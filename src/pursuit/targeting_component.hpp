#pragma once

#include "core/vector3.hpp"
#include "nfs/freeroam_racers.hpp"
#include "nfs/mw05/native.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/racer_heat_controller.hpp"
#include "pursuit/types/pursuit_target.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa {
struct SPoliceConfiguration;
struct SPoliceHookState;
}

namespace cpa::runtime {

using PursuitTargetContext = cpa::PursuitTarget;

class AudioComponent;
class HudComponent;
class PursuitComponent;
class RaceComponent;

// Resolves and selects suspects and reconciles police targets with the live world.
class TargetingComponent final {
public:
    TargetingComponent(
        void (*log)(const char*),
        const SPoliceConfiguration& config,
        const SPoliceHookState& hooks,
        AudioComponent& audio,
        HudComponent& hud,
        PursuitComponent& pursuit,
        RaceComponent& race);
    TargetingComponent(const TargetingComponent&) = delete;
    TargetingComponent& operator=(const TargetingComponent&) = delete;

    cpa::nfs::CFreeroamRacers& FreeroamRacers() { return m_freeroamRacers; }
    cpa::nfs::CFreeroamRacers const& FreeroamRacers() const { return m_freeroamRacers; }
    CRacerHeatController& RacerHeat() { return m_racerHeat; }
    CRacerHeatController const& RacerHeat() const { return m_racerHeat; }

    float DistanceSquared(const Vector3& a, const Vector3& b);
    bool IsRacerDetected(
        void* playerVehicle, const PursuitTargetContext& target);
    void UpdatePlayerPursuitObservation(
        void* playerVehicle, DWORD now);
    bool DispatchNativeCopToSpeedingRacer(
        void* playerVehicle, void* playerSimable,
        PursuitTargetContext& offender);
    void UpdateSpeedingRacerDetection(
        void* playerVehicle, void* playerSimable, DWORD now);
    PursuitTargetContext* FindPursuitTarget(void* simable);
    void ObservePoliceRacePursuitContinuation();
    bool SuspendPoliceRacePursuit(
        EPolicePursuitTransitionReason reason,
        DWORD now);
    bool UpdateContinuedPursuit(
        void* playerVehicle,
        void* playerSimable,
        DWORD now);
    bool IsSelectablePursuitTarget(
        const PursuitTargetContext& target,
        bool policeRace);
    void RestorePreviousPursuitTarget(
        void* playerVehicle,
        void* playerSimable,
        void* previousTarget,
        bool policeRace);
    void UpdatePursuitTargetSelection(
        void* playerVehicle,
        void* playerSimable,
        bool policeRace,
        DWORD now);
    void RefreshPursuitTargets(
        void* playerVehicle, void* playerSimable);
    void* SelectStableRacer(void* playerVehicle);
    game::ActiveVehicleAudioComponent** ActiveVehicleComponents(
        int* countOut);
    bool IsTargetPresentInCurrentComponents(
        const PursuitTargetContext& target);
    bool IsCurrentWorldTarget(
        const PursuitTargetContext& target,
        bool requireStable = true);
    void RefreshFreeRoamTargets(
        void* playerVehicle, void* playerSimable);
    void SynchronizeRacerHeat();
    PursuitTargetContext* SelectBalancedTarget(
        void* copVehicle,
        bool actionableViolationOnly = false);
    void RefreshNativePursuitState();
    void RetargetAllCops(
        void* playerVehicle, void* playerSimable, void* racer);

private:
    bool IsUsableRacer(void* wantedSimable);
    void* ResolveExistingPursuitForTarget(
        PursuitTargetContext& offender);
    bool JoinExistingPursuitTarget(
        void* playerVehicle, void* playerSimable,
        PursuitTargetContext& offender,
        DWORD now);
    PursuitTargetContext*
    ResolveContinuedPursuitTarget();
    PursuitTargetContext* SelectNextPursuitTarget(
        bool policeRace);
    const PursuitTargetContext* PreviousTarget(
        void* simable, void* vehicle,
        std::uint32_t worldGeneration);
    bool VehicleCanBePursued(void* vehicle);
    bool IsPoliceVehicle(void* vehicle, void* ai);
    void AssignCopGoal(void* ai, PursuitTargetContext* target);
    void RepairCopTargets(void* playerSimable);

    void (*m_log)(const char*);
    const SPoliceConfiguration& m_config;
    const SPoliceHookState& m_hooks;
    AudioComponent& m_audioComponent;
    HudComponent& m_hudComponent;
    PursuitComponent& m_pursuitComponent;
    RaceComponent& m_raceComponent;

    cpa::nfs::CFreeroamRacers m_freeroamRacers;
    CRacerHeatController m_racerHeat;
};

}  // namespace cpa::runtime
