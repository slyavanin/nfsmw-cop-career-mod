#pragma once

#include <cstdint>

namespace cpa {

enum class EPursuitTargetSource : std::uint8_t {
    Unknown,
    Race,
    FreeRoam,
};

struct PursuitTarget {
    void* simable = nullptr;
    void* vehicle = nullptr;
    void* vehicleAi = nullptr;
    void* pursuit = nullptr;
    std::uint32_t worldGeneration = 0;
    EPursuitTargetSource source =
        EPursuitTargetSource::Unknown;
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
};

}  // namespace cpa
