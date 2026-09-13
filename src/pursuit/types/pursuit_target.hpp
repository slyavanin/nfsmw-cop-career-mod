#pragma once

#include "nfs/mw05/types.hpp"
#include "world/world_vehicle_ref.hpp"

#include "pursuit/enums/pursuit_target_enums.hpp"

#include <cstdint>

namespace cpa
{
struct PursuitTarget
{
    native::ISimable* simable = nullptr;
    native::IVehicle* vehicle = nullptr;
    native::IVehicleAI* vehicleAi = nullptr;
    native::IPursuit* pursuit = nullptr;
    std::uint32_t worldGeneration = 0;
    WorldVehicleRef worldVehicle;
    EPursuitTargetSource source = EPursuitTargetSource::Unknown;
    std::uint32_t stableRefreshCount = 0;
    std::uint32_t speedingSince = 0;
    std::uint32_t violationLastSeen = 0;
    std::uint32_t nextArrestStopEnforcement = 0;
    std::uint32_t arrestedAt = 0;
    bool despawnRequested = false;
    int raceIndex = -1;
    int assignedCops = 0;
    float distanceToPlayerSquared = 0.0f;
    int nativeCopCount = 0;
    float cooldownSecondsRemaining = 0.0f;
    float pursuitElapsedSeconds = 0.0f;
    float lastPursuitHeat = 0.0f;
    float arrestProgress = 0.0f;
    bool inSight = false;
    bool canShowBusted = false;
    bool actionableViolation = false;
    // Durable physical arrest, including race arrests retained into free roam.
    bool arrestedInFreeRoam = false;
    bool arrestStopApplied = false;
    bool arrestPhysicsApplied = false;

    // Carry the physical arrest across refreshes of the same world identity.
    // Heat and violation history have source-specific retention rules.
    void RetainArrestState(const PursuitTarget& previous)
    {
        arrestedInFreeRoam = previous.arrestedInFreeRoam;
        arrestedAt = previous.arrestedAt;
        despawnRequested = previous.despawnRequested;
        arrestStopApplied = previous.arrestStopApplied;
        arrestPhysicsApplied = previous.arrestPhysicsApplied;
        nextArrestStopEnforcement = previous.nextArrestStopEnforcement;
    }
};
} // namespace cpa
