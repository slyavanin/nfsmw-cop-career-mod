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

struct PursuitChaseLockUpdate {
    bool applied = false;
    bool sightRestored = false;
    bool targetReactivated = false;
    bool stateRestored = false;
    PursuitStatus previousStatus = PursuitStatus::Unknown;
};

constexpr bool IsTerminalPursuitStatus(PursuitStatus status) {
    return status == PursuitStatus::Busted ||
        status == PursuitStatus::Evaded;
}

constexpr bool IsCompletedPursuit(
    PursuitStatus status, bool perpetratorBusted) {
    return perpetratorBusted ||
        IsTerminalPursuitStatus(status);
}

class PursuitFacade final {
public:
    static void* Target(void* pursuit);
    static int CopCount(void* pursuit);
    static int HudUnitCount(void* pursuit);
    static float CooldownSecondsRemaining(void* pursuit);
    static bool PerpInSight(void* pursuit);
    static float ArrestProgress(void* pursuit);
    static bool MeterCanShowBusted(void* pursuit);
    static bool IsPerpBusted(void* pursuit);
    static PursuitStatus Status(void* pursuit);
    static bool InCooldown(void* pursuit);
    static bool IsSupported(void* pursuit);
    static PursuitChaseLockUpdate KeepRaceTargetActive(
        void* pursuit);
    static void* TargetSimable(void* target);
    static bool TargetActive(void* target);
    static bool RemoveVehicle(void* pursuit, void* vehicle);
    static void AcquireTarget(void* target, void* simable);
    static void ClearTarget(void* target);
};

}  // namespace cpa::nfs
