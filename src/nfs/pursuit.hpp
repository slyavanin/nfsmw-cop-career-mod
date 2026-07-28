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

// Non-owning view over the native AITarget embedded in an AIVehicle or
// returned by AIPursuit. The target's lifetime remains owned by the game.
class CAITarget final {
public:
    CAITarget() = default;
    explicit CAITarget(void* pNativeTarget);

    bool IsValid() const;
    void* GetNativeObject() const;
    void* GetSimable() const;
    bool IsActive() const;
    void Acquire(void* pSimable) const;
    void Clear() const;

private:
    void* m_pNativeTarget = nullptr;
};

// Non-owning view over a native AIPursuit. This is the only class that knows
// the recovered virtual slots and mutable chase-state layout.
class CAIPursuit final {
public:
    CAIPursuit() = default;
    explicit CAIPursuit(void* pNativePursuit);

    bool IsValid() const;
    void* GetNativeObject() const;
    CAITarget GetTarget() const;
    void* GetTargetSimable() const;
    int GetCopCount() const;
    int GetHudUnitCount() const;
    float GetCooldownSecondsRemaining() const;
    bool IsPerpInSight() const;
    float GetArrestProgress() const;
    bool CanShowBustedMeter() const;
    bool IsPerpBusted() const;
    PursuitStatus GetStatus() const;
    bool IsInCooldown() const;
    bool RemoveVehicle(void* pVehicle) const;
    PursuitChaseLockUpdate KeepRaceTargetActive() const;

private:
    void* m_pNativePursuit = nullptr;
};

// Compatibility shim for code that has not yet crossed an object boundary.
// New code should construct CAIPursuit/CAITarget at that boundary.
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
