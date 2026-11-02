#pragma once

#include "ai/ai_target.hpp"

#include "pursuit/pursuit_enums.hpp"

#include "platform/mw05/types.hpp"

#include <cstddef>
#include <cstdint>

#include "platform/mw05/interface_slots.hpp"

namespace cpa::nfs
{
// Application status includes Unknown for an unreadable native interface.
// Values 0..4 match MW05::ePursuitStatus.

struct PursuitRuntimeState
{
    PursuitStatus status = PursuitStatus::Unknown;
    NFSPluginSDK::MW05::AITarget* target = nullptr;
    NFSPluginSDK::MW05::ISimable* targetSimable = nullptr;
    int currentLevel = 0;
    int copCount = 0;
    int fullyEngagedCopCount = 0;
    int helicopterSpawnCount = 0;
    int copsNeeded = 0;
    int copsRequiredToEvade = 0;
    int fullyEngagedCopsEvaded = 0;
    int copsToTriggerBackup = 0;
    float spawnCopTimer = 0.0f;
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

struct PursuitTakedownDetails
{
    std::uint32_t vehicleType = 0;
    int bonusMultiplier = 0;
    int reputationPoints = 0;
};

struct PursuitDiagnosticState
{
    bool participantsReadable = false;
    int participantCount = -1;
    float cooldownSecondsRemaining = 0.0f;
    int perpInSight = -1;
};

constexpr bool IsTerminalPursuitStatus(PursuitStatus status)
{
    return status == PursuitStatus::Busted || status == PursuitStatus::Evaded;
}

constexpr bool IsCompletedPursuit(PursuitStatus status, bool perpetratorBusted)
{
    return perpetratorBusted || IsTerminalPursuitStatus(status);
}

// Non-owning view over MW05::IPursuit, a secondary AIPursuit interface.
// The constructor accepts IPursuit*, never the primary AIPursuit address.
// Native methods follow SDK names. Report/Restore/Read/SetHeatRange are local
// operations over the supported build, not declarations of SDK methods.
class IPursuitView final
{
public:
    using NativeType = NFSPluginSDK::MW05::IPursuit;
    IPursuitView() = default;
    explicit IPursuitView(NativeType* pNativePursuit);

    bool IsValid() const;
    NativeType* GetNativeObject() const;
    CAITarget GetTarget() const;
    NFSPluginSDK::MW05::ISimable* GetTargetSimable() const;
    PursuitFormation GetFormationType() const;
    bool IsCollapseActive() const;
    int GetNumCops() const;
    native::IVehicle* GetCopVehicle(int index) const;
    int GetNumCopsDestroyed() const;
    PursuitTakedownDetails GetTakedownDetails() const;
    PursuitDiagnosticState GetDiagnosticState() const;
    int GetNumCopsRemainingInWave() const;
    float GetPursuitDuration() const;
    // Unknown telemetry must not look like a zero-duration, zero-loss pursuit.
    bool ReadOutcomeStatistics(float& duration, int& destroyedCops) const;
    float GetEvadeLevel() const;
    float GetCoolDownTimeRemaining() const;
    float GetCoolDownTimeRequired() const;
    float GetTimeToBackupSpawned() const;
    bool IsPerpInSight() const;
    float GetArrestProgress() const;
    bool CanPursuitMeterShowBusted() const;
    bool IsPerpBusted() const;
    PursuitStatus GetPursuitStatus() const;
    bool IsInCooldown() const;
    bool ShouldEnd() const;
    bool AddVehicle(native::IVehicle* pVehicle) const;
    bool RemoveVehicle(native::IVehicle* pVehicle) const;
    bool AddRoadBlock(native::IRoadBlock* pRoadBlock) const;
    int RequestRoadBlock() const;
    static bool CanRequestEquipmentRoadblocks();
    bool ReadRoadblockState(bool& active, bool& pending, int& deployed) const;
    bool BeginEquipmentRoadblockRequest() const;
    bool CancelEquipmentRoadblockRequest() const;
    native::GroundSupportRequest* RequestGroundSupport() const;
    void ClearGroundSupportRequest() const;
    void EndCurrentFormation() const;
    void BailPursuit() const;
    void EndPursuitEnteringSafehouse() const;
    void LockInPursuitAttribs() const;
    native::Attrib::Gen::pursuitlevels* GetPursuitLevelAttrib() const;
    bool IsPlayerPursuit() const;
    void SetBustedTimerToZero() const;

    // Publishes the complete observation state expected by AIPursuit::OnTask.
    // Writing only mIsPerpInSight is ineffective because the native task
    // recomputes it from mTimeSinceAnyCopSawPerp on its next tick.
    bool ReportPerpSighted() const;
    // Completes the stock rediscovery transaction recovered from
    // AIPursuit::OnTask: clear the cooldown presentation and return the
    // pursuit state machine to active chase.
    bool RestoreActiveChase() const;
    bool ReadRuntimeState(PursuitRuntimeState& state) const;
    // Bounds consumed by the native fractional heat escalation in OnTask.
    // Does not assign heat or change the tier/profile itself.
    bool SetHeatRange(float minimum, float maximum) const;

    void* GetMethodAddress(mw05::IPursuitSlot method) const;

private:
    NativeType* m_pNativePursuit = nullptr;
};
} // namespace cpa::nfs
