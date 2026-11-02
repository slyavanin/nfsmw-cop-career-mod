#pragma once
#include "platform/sdk.hpp"

#include "pursuit/pursuit_target.hpp"
#include "world/world_vehicle_ref.hpp"
#include <vector>

namespace cpa
{
class CWorldSystem;
class CPlayerSystem;

namespace nfs
{
class CVehicleSystem;
class CAISystem;
} // namespace nfs
} // namespace cpa

namespace cpa::runtime
{
class CRaceSystem;
class CPursuitSystem;
class CPlatformSystem;
class TargetingComponent;

struct PoliceAssignmentContext
{
    CWorldSystem& world;
    nfs::CVehicleSystem& vehicles;
    nfs::CAISystem& ai;
    CPlayerSystem& player;
    CRaceSystem& race;
    CPursuitSystem& pursuit;
    CPlatformSystem& platform;
    TargetingComponent& targeting;
};

// Owns AI-unit assignments and asynchronous replacement handoffs. Targeting
// supplies selection/visibility policy; this controller changes native membership.
class PoliceAssignmentController final
{
public:
    void RetargetAllCops(
        const PoliceAssignmentContext& context,
        native::IVehicle* playerVehicle,
        native::ISimable* playerSimable,
        native::ISimable* racer
    );
    void ObserveRaceCopAssignments(const PoliceAssignmentContext& context);
    void ResetRaceCopAssignments();
    void ResetDiagnostics()
    {
        m_lastCopCount = m_lastTargetCount = -1;
    }

private:
    int m_lastCopCount = -1;
    int m_lastTargetCount = -1;
    struct RaceCopAssignment
    {
        WorldVehicleRef cop;
        WorldVehicleRef target;
        bool awaitingReplacement = false;
    };

    bool DispatchCopToTarget(const PoliceAssignmentContext& context, native::IVehicle* vehicle, PursuitTarget& target);
    void RepairCopTargets(const PoliceAssignmentContext& context, native::ISimable* playerSimable);

    std::vector<RaceCopAssignment> m_assignments;
    native::GRaceParameters* m_event = nullptr;
    std::uint32_t m_generation = 0;
};
} // namespace cpa::runtime
