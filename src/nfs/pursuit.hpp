#pragma once

#include <cstddef>
#include <cstdint>

namespace cpa::nfs {

enum class PursuitStatus : int {
    Unknown = -1,
    InitialChase = 0,
    BackupRequested = 1,
    Cooldown = 2,
    Busted = 3,
    Evaded = 4,
};

// Exact slot order of the supported build's 81-entry IPursuit vtable.
// GetMethodAddress() exposes uncommon methods without guessing a primary
// AIPursuit pointer or crossing into one of its neighboring base vtables.
enum class PursuitMethod : std::size_t {
    Destructor = 0,
    IsTarget = 1,
    GetTarget = 2,
    GetNumCops = 3,
    GetNumHeliSpawns = 4,
    GetNumCopsFullyEngaged = 5,
    GetPursuitDuration = 6,
    GetEvadeLevel = 7,
    GetCoolDownTimeRemaining = 8,
    GetCoolDownTimeRequired = 9,
    IsPerpInSight = 10,
    IsPursuitBailed = 11,
    IsCollapseActive = 12,
    AttemptingToReAcquire = 13,
    GetLastKnownLocation = 14,
    GetRoadBlock = 15,
    GetNearestCopInRoadblock = 16,
    RequestGroundSupport = 17,
    ClearGroundSupportRequest = 18,
    IsSupportVehicle = 19,
    CopRequest = 20,
    PendingRoadBlockRequest = 21,
    IsFinisherActive = 22,
    TimeToFinisherAttempt = 23,
    TimeUntilBusted = 24,
    PursuitMeterCanShowBusted = 25,
    GetFormationType = 26,
    EndCurrentFormation = 27,
    ShouldEnd = 28,
    IsPerpBusted = 29,
    AddVehicle = 30,
    RemoveVehicle = 31,
    AddRoadBlock = 32,
    RequestRoadBlock = 33,
    IsHeliInPursuit = 34,
    IsPlayerPursuit = 35,
    ContingentHasActiveCops = 36,
    GetNumCopsDamaged = 37,
    GetNumCopsDestroyed = 38,
    IncNumCopsDestroyed = 39,
    GetTotalNumCopsInvolved = 40,
    GetNumRoadblocksDodged = 41,
    GetNumRoadblocksDeployed = 42,
    GetValueOfPropertyDamaged = 43,
    GetNumPropertyDamaged = 44,
    GetNumTrafficCarsHit = 45,
    GetNumSpikeStripsDodged = 46,
    GetNumSpikeStripsDeployed = 47,
    GetNumHeliSpikeStripDeployed = 48,
    GetNumCopCarsDeployed = 49,
    GetNumSupportVehiclesDeployed = 50,
    GetNumCopsInWave = 51,
    GetNumCopsRemainingInWave = 52,
    GetCopDestroyedBonusMultiplier = 53,
    GetMostRecentCopDestroyedRepPoints = 54,
    GetMostRecentCopDestroyedType = 55,
    CalcTotalCostToState = 56,
    AddVehicleToContingent = 57,
    NotifyRoadblockDodged = 58,
    NotifyRoadblockDeployed = 59,
    NotifyCopDamaged = 60,
    NotifyPropertyDamaged = 61,
    NotifyTrafficCarHit = 62,
    NotifySpikeStripsDodged = 63,
    NotifySpikeStripDeployed = 64,
    NotifyHeliSpikeStripDeployed = 65,
    NotifyCopCarDeployed = 66,
    NotifySupportVehicleDeployed = 67,
    BailPursuit = 68,
    GetPursuitStatus = 69,
    GetTimeToBackupSpawned = 70,
    SkidHitEnabled = 71,
    GetBackupETA = 72,
    GetIsAJerk = 73,
    GetMinDistanceToTarget = 74,
    SpikesHit = 75,
    EndPursuitEnteringSafehouse = 76,
    GetEnterSafehouseOnDone = 77,
    LockInPursuitAttribs = 78,
    SetBustedTimerToZero = 79,
    GetPursuitLevelAttrib = 80,
    Count = 81,
};

struct PursuitRuntimeState {
    PursuitStatus status = PursuitStatus::Unknown;
    void* target = nullptr;
    void* targetSimable = nullptr;
    int currentLevel = 0;
    int copCount = 0;
    int fullyEngagedCopCount = 0;
    int helicopterSpawnCount = 0;
    float baseHeat = 0.0f;
    float maximumHeat = 0.0f;
    float heatScale = 0.0f;
    float pursuitDuration = 0.0f;
    float evadeLevel = 0.0f;
    float cooldownRemaining = 0.0f;
    float cooldownRequired = 0.0f;
    float pursuitMeter = 0.0f;
    float bustedTimer = 0.0f;
    float bustedIncrement = 0.0f;
    float backupCountdown = 0.0f;
    float minimumDistanceToTarget = 0.0f;
    float hiddenZoneTime = 0.0f;
    float timeSinceAnyCopSawPerp = 0.0f;
    float lastKnownLocation[3]{};
    bool perpInSight = false;
    bool perpBusted = false;
    bool bailed = false;
    bool collapseActive = false;
    bool enterSafehouseOnDone = false;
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
    float GetElapsedSeconds() const;
    float GetEvadeLevel() const;
    float GetCooldownSecondsRemaining() const;
    float GetCooldownSecondsRequired() const;
    float GetBackupCountdownSeconds() const;
    bool IsPerpInSight() const;
    float GetArrestProgress() const;
    bool CanShowBustedMeter() const;
    bool IsPerpBusted() const;
    PursuitStatus GetStatus() const;
    bool IsInCooldown() const;
    bool ShouldEnd() const;
    bool AddVehicle(void* pVehicle) const;
    bool RemoveVehicle(void* pVehicle) const;
    bool AddRoadBlock(void* pRoadBlock) const;
    int RequestRoadBlock() const;
    void* RequestGroundSupport() const;
    void ClearGroundSupportRequest() const;
    void EndCurrentFormation() const;
    void BailPursuit() const;
    void EndPursuitEnteringSafehouse() const;
    void LockInPursuitAttributes() const;
    void SetBustedTimerToZero() const;

    // Publishes the complete observation state expected by AIPursuit::OnTask.
    // Writing only mIsPerpInSight is ineffective because the native task
    // recomputes it from mTimeSinceAnyCopSawPerp on its next tick.
    bool ReportPerpSighted() const;
    // Completes the stock rediscovery transaction recovered from
    // AIPursuit::OnTask: clear the cooldown presentation and return the
    // pursuit state machine to active chase.
    bool RestoreActiveChaseFromPlayerSight() const;
    bool ReadRuntimeState(PursuitRuntimeState& state) const;
    // Bounds consumed by the native fractional heat escalation in OnTask.
    // Does not assign heat or change the tier/profile itself.
    bool SetHeatRange(float minimum, float maximum) const;

    void* GetMethodAddress(PursuitMethod method) const;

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
    static float ElapsedSeconds(void* pursuit);
    static float CooldownSecondsRemaining(void* pursuit);
    static bool PerpInSight(void* pursuit);
    static float ArrestProgress(void* pursuit);
    static bool MeterCanShowBusted(void* pursuit);
    static bool IsPerpBusted(void* pursuit);
    static PursuitStatus Status(void* pursuit);
    static bool InCooldown(void* pursuit);
    static bool IsSupported(void* pursuit);
    static void* TargetSimable(void* target);
    static bool TargetActive(void* target);
    static bool RemoveVehicle(void* pursuit, void* vehicle);
    static void AcquireTarget(void* target, void* simable);
    static void ClearTarget(void* target);
};

}  // namespace cpa::nfs
