#pragma once

namespace cpa::nfs {

enum class PursuitStatus : int {
    Unknown = -1,
    InitialChase = 0,
    BackupRequested = 1,
    Cooldown = 2,
    Busted = 3,
    Evaded = 4,
};

void* PursuitTarget(void* pursuit);
int PursuitCopCount(void* pursuit);
int PursuitHudUnitCount(void* pursuit);
float PursuitEvadeLevel(void* pursuit);
bool PursuitPerpInSight(void* pursuit);
float PursuitTimeUntilBusted(void* pursuit);
bool PursuitMeterCanShowBusted(void* pursuit);
bool PursuitIsPerpBusted(void* pursuit);
PursuitStatus GetPursuitStatus(void* pursuit);
bool PursuitInCooldown(void* pursuit);
bool IsSupportedPursuit(void* pursuit);
void* TargetSimable(void* target);
bool TargetActive(void* target);
bool RemovePursuitVehicle(void* pursuit, void* vehicle);
void AcquireTarget(void* target, void* simable);
void ClearTarget(void* target);

}  // namespace cpa::nfs
