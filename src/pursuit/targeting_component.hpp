#pragma once

#include "nfs/mw05/types.hpp"

#include "core/vector3.hpp"
#include "nfs/mw05/native.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/racer_heat_controller.hpp"
#include "pursuit/types/pursuit_target.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>
#include <windows.h>

namespace cpa::runtime
{
using PursuitTargetContext = PursuitTarget;

// Resolves and selects suspects and reconciles police targets with the live world.
class TargetingComponent final
{
public:
    TargetingComponent() = default;
    TargetingComponent(const TargetingComponent&) = delete;
    TargetingComponent& operator=(const TargetingComponent&) = delete;

    CRacerHeatController& RacerHeat()
    {
        return m_racerHeat;
    }

    const CRacerHeatController& RacerHeat() const
    {
        return m_racerHeat;
    }

    // Shared police visibility policy for detection, pursuit observation and racer markers.
    bool IsRacerDetected(native::IVehicle* vehicle);
    bool IsRacerVisibleToPlayer(native::IVehicle* vehicle);
    void UpdatePlayerPursuitObservation(DWORD now);
    bool DispatchNativeCopToSpeedingRacer(
        native::IVehicle* playerVehicle,
        native::ISimable* playerSimable,
        PursuitTargetContext& offender
    );
    void UpdateSpeedingRacerDetection(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now);
    PursuitTargetContext* FindPursuitTarget(native::ISimable* simable);
    bool IsUsableRacer(native::ISimable* wantedSimable);
    void ObservePoliceRacePursuitContinuation();
    bool SuspendPoliceRacePursuit(EPolicePursuitTransitionReason reason, DWORD now);
    bool UpdateContinuedPursuit(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now);
    bool IsSelectablePursuitTarget(const PursuitTargetContext& target, bool policeRace);
    void RestorePreviousPursuitTarget(
        native::IVehicle* playerVehicle,
        native::ISimable* playerSimable,
        native::ISimable* previousTarget,
        bool policeRace
    );
    void UpdatePursuitTargetSelection(
        native::IVehicle* playerVehicle,
        native::ISimable* playerSimable,
        bool policeRace,
        DWORD now
    );
    void RefreshPursuitTargets(native::IVehicle* playerVehicle, native::ISimable* playerSimable);
    native::ISimable* SelectStableRacer(native::IVehicle* playerVehicle);
    bool IsTargetPresentInWorld(const PursuitTargetContext& target);
    bool IsCurrentWorldTarget(const PursuitTargetContext& target, bool requireStable = true);
    void RefreshFreeRoamTargets(native::IVehicle* playerVehicle, native::ISimable* playerSimable);
    void SynchronizeRacerHeat();
    PursuitTargetContext* SelectBalancedTarget(
        native::IVehicle* copVehicle,
        bool actionableViolationOnly = false,
        bool raceTargetsOnly = false
    );
    void RefreshNativePursuitState();
    void RetargetAllCops(native::IVehicle* playerVehicle, native::ISimable* playerSimable, native::ISimable* racer);
    void ObserveRaceCopAssignments();
    void ResetRaceCopAssignments();

private:
    struct RaceCopAssignment
    {
        WorldVehicleRef cop;
        WorldVehicleRef target;
        bool awaitingReplacement = false;
    };
    bool DispatchRaceCop(native::IVehicle* vehicle, PursuitTargetContext& target);
    std::vector<RaceCopAssignment> m_raceCopAssignments;
    native::GRaceParameters* m_copAssignmentRace = nullptr;
    std::uint32_t m_copAssignmentGeneration = 0;
    native::IPursuit* ResolveExistingPursuitForTarget(PursuitTargetContext& offender);
    bool JoinExistingPursuitTarget(
        native::IVehicle* playerVehicle,
        native::ISimable* playerSimable,
        PursuitTargetContext& offender,
        DWORD now
    );
    PursuitTargetContext* ResolveContinuedPursuitTarget();
    PursuitTargetContext* SelectNextPursuitTarget(bool policeRace);
    const PursuitTargetContext* PreviousTarget(
        native::ISimable* simable,
        native::IVehicle* vehicle,
        std::uint32_t worldGeneration
    );
    bool VehicleCanBePursued(native::IVehicle* vehicle);
    bool IsPoliceVehicle(native::IVehicle* vehicle, native::IVehicleAI* ai);
    void AssignCopGoal(native::IVehicleAI* ai, PursuitTargetContext* target);
    void RepairCopTargets(native::ISimable* playerSimable);

    CRacerHeatController m_racerHeat;
};
} // namespace cpa::runtime
