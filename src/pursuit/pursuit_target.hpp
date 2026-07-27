#pragma once

namespace cpa {

struct PursuitTarget {
    void* simable = nullptr;
    void* vehicle = nullptr;
    void* vehicleAi = nullptr;
    void* pursuit = nullptr;
    int raceIndex = -1;
    int assignedCops = 0;
    float distanceToPlayerSquared = 0.0f;
    int nativeCopCount = 0;
    float cooldownSecondsRemaining = 0.0f;
    float arrestProgress = 0.0f;
    bool inSight = false;
    bool canShowBusted = false;
};

}  // namespace cpa
