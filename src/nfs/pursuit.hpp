#pragma once

namespace cpa::nfs {

void* PursuitTarget(void* pursuit);
int PursuitCopCount(void* pursuit);
float PursuitEvadeLevel(void* pursuit);
bool PursuitPerpInSight(void* pursuit);
float PursuitTimeUntilBusted(void* pursuit);
bool PursuitMeterCanShowBusted(void* pursuit);
bool IsSupportedPursuit(void* pursuit);
void* TargetSimable(void* target);
bool TargetActive(void* target);
bool RemovePursuitVehicle(void* pursuit, void* vehicle);
void AcquireTarget(void* target, void* simable);
void ClearTarget(void* target);

}  // namespace cpa::nfs
