#pragma once

#include "platform/mw05/types.hpp"

#include "core/vector3.hpp"
#include "platform/mw05/native.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/racer_heat_controller.hpp"
#include "pursuit/pursuit_target.hpp"
#include "pursuit/pursuit_targets.hpp"
#include "pursuit/police_assignment_controller.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime
{
using PursuitTargetContext = PursuitTarget;

// Resolves and selects suspects and reconciles police targets with the live world.
class TargetingComponent final
{
public:
    const PursuitTargets& GetTargets() const
    {
        return m_targets;
    }
    void ClearCopAssignments();
    TargetingComponent() = default;
    TargetingComponent(const TargetingComponent&) = delete;
    TargetingComponent& operator=(const TargetingComponent&) = delete;

    CRacerHeatController& GetRacerHeat()
    {
        return m_racerHeat;
    }

    const CRacerHeatController& GetRacerHeat() const
    {
        return m_racerHeat;
    }

    // Shared police visibility policy for detection, pursuit observation and racer markers.
    bool IsRacerDetected(native::IVehicle* vehicle);
    bool IsRacerVisibleToPlayer(native::IVehicle* vehicle);
    void UpdatePlayerPursuitObservation(DWORD now);
    void UpdateSpeedingRacerDetection(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now);
    const PursuitTargetContext* FindPursuitTarget(native::ISimable* simable) const;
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
    friend class CPursuitSystem;
    PursuitTargetContext* FindMutableTarget(native::ISimable* simable);
    PursuitTargets m_targets;
    friend class PoliceAssignmentController;
    PoliceAssignmentContext GetAssignmentContext();
    PoliceAssignmentController m_assignments;
    native::IPursuit* ResolveExistingPursuitForTarget(PursuitTargetContext& offender);
    PursuitTargetContext* ResolveContinuedPursuitTarget();
    PursuitTargetContext* SelectNextPursuitTarget(bool policeRace);
    const PursuitTargetContext* GetPreviousTarget(
        native::ISimable* simable,
        native::IVehicle* vehicle,
        std::uint32_t worldGeneration
    );
    bool CanPursueVehicle(native::IVehicle* vehicle);
    bool IsPoliceVehicle(native::IVehicle* vehicle, native::IVehicleAI* ai);

    CRacerHeatController m_racerHeat;
};
} // namespace cpa::runtime
