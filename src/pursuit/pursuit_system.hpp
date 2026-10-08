#pragma once
#include "core/listeners.hpp"
#include "action/action_listener.hpp"
#include "pursuit/arrest_listener.hpp"
#include "world/world_listener.hpp"
#include "race/race_status.hpp"

#include "pursuit/backup/backup_component.hpp"
#include "pursuit/targeting_component.hpp"

#include "platform/mw05/types.hpp"

#include "player/police_player_context.hpp"
#include "pursuit/police_pursuit.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/pursuit.hpp"
#include "pursuit/pursuit_state.hpp"
#include "pursuit/pursuit_target.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime
{
using PursuitTargetContext = PursuitTarget;

enum class RacePursuitRequestResult
{
    NoRequest, Deferred, Started
};

// Owns pursuit rules, target selection, backup and world-transition cleanup.
// Coordinates the gameplay update in the native callback order.
class CPursuitSystem final : public IWorldListener, public IActionListener
{
    EAction m_startPursuitAction = EAction::NULL_ACTION;
    bool m_startPursuitRequested = false;
    std::uint64_t m_startPursuitSerial = 0;
    std::uint32_t m_startPursuitGeneration = 0;
    ActionSource m_startPursuitSource{};
    TargetingComponent m_targeting;
    BackupComponent m_backup;
    Listeners<IPoliceArrestListener> m_arrestListeners;

public:
    TargetingComponent* const pTargeting = &m_targeting;
    BackupComponent* const pBackup = &m_backup;
    CPursuitSystem() = default;

    void AddListener(IPoliceArrestListener* listener)
    {
        m_arrestListeners.AddListener(listener);
    }

    void RemoveListener(IPoliceArrestListener* listener)
    {
        m_arrestListeners.RemoveListener(listener);
    }

    void OnWorldGenerationChanged(std::uint32_t previous, std::uint32_t) override
    {
        m_startPursuitRequested = false;
        // Native detach must remain in its safe post-AICopManager phase.
        if (previous)
        {
            m_pursuit.ResetTargets();
        }
    }

    void Reset();
    void ResetNativeRegistration();
    void OnVehicleForceStopOff(native::IVehicle* vehicle, std::uint32_t flags);
    void OnRacerDriveTaskUpdate(void* task, float dt);
    CPursuitSystem(const CPursuitSystem&) = delete;
    CPursuitSystem& operator=(const CPursuitSystem&) = delete;

    nfs::IPursuitView GetPursuit(native::IPursuit* object) const
    {
        return nfs::IPursuitView(object);
    }

    CPolicePursuit& Pursuit()
    {
        return m_pursuit;
    }

    const CPolicePursuit& Pursuit() const
    {
        return m_pursuit;
    }

    CPolicePursuitContinuation& PursuitContinuation()
    {
        return m_pursuitContinuation;
    }

    const CPolicePursuitContinuation& PursuitContinuation() const
    {
        return m_pursuitContinuation;
    }

    void ReleaseRaceArrests(const nfs::GRaceStatusView& race);
    void RegisterActions();
    EAction StartPursuitAction() const { return m_startPursuitAction; }
    void OnActionStartPursuit(const ActionEvent& event);
    void OnActionsReset(const ActionSource& source) override;
    bool ConsumeStartPursuitRequest();
    void ClearStartPursuitRequest() { m_startPursuitRequested = false; }
    bool RefreshJoinRetry(DWORD now);
    void ReleaseResolvedRaceTarget();
    RacePursuitRequestResult TryStartRacePursuit(
        native::IVehicle* playerVehicle,
        native::ISimable* playerSimable,
        bool keyPressed,
        bool automatic
    );
    void CompleteRacePursuit(bool victory);
    void ReconcileWorldAvailability();

    void SetBarrierFilterSupported(bool supported)
    {
        m_pursuitState.m_bBarrierFilterSupported = supported;
    }

    bool IsBarrierFilterSupported() const
    {
        return m_pursuitState.m_bBarrierFilterSupported;
    }

    void SynchronizePlayerPursuitSight();
    void DetachPlayerFromPursuit(bool preserveTargetSwitch = false);
    bool CanLeavePursuit();
    bool RequestLeavePursuit();
    bool PoliceRuntimeHooksActive();
    bool PolicePlayerMode(native::IVehicle** playerVehicleOut, native::ISimable** playerSimableOut);
    bool ClearPlayerLocalOffenderPursuitLink(native::IVehicle* playerVehicle);
    bool PreparePolicePlayerRequest(native::IVehicle* playerVehicle, native::ISimable* playerSimable);
    void SynchronizePolicePlayerPursuit(native::IVehicle* playerVehicle, DWORD now);
    void ResetBustedAiStopState();
    void FormatPoliceTargetLabel(const PursuitTargetContext& target, char* text, std::size_t size);
    bool PlayerPursuitPresentationActive();
    void UpdateController();
    void* OnFindInterface(void* interfaceList, void* handle);
    void AcceptNativePolicePlayerRegistration(
        native::IPursuit* pursuitTask,
        native::IVehicle* playerVehicle,
        bool nativeAddSucceeded
    );
    void OnRegisterPolicePlayerWithNewPursuitTask(native::IPursuit* pursuitTask, std::uint32_t nativeAddResult);
    void OnCopManagerUpdate(native::AICopManager* manager);
    void OnSetCopGoal(native::IPursuitAI* self, native::AITarget* requestedTarget, native::ISimable* requestedSimable);
    void OnScriptSpawnCop(void* requestedElement, const char* vehicleName, bool inPursuit, bool roadBlock);
    bool PreparePlayerInterfaceHandles();

private:
    void LogPlayerPursuitTelemetry(DWORD now);
    void CancelOutgoingPolicePlayerPursuitRequest(native::AICopManager* manager);
    void CompletePoliceWorldTransitionCleanup();
    void ApplyPlayerBarrierFilter();
    void RestorePlayerBarrierFilter();
    SPolicePlayerFrameContext CapturePolicePlayerFrame();
    bool IsVehicleInCopManagerPoliceRoster(
        native::AICopManager* manager,
        native::IVehicle* vehicle,
        int* rosterCount = nullptr
    );
    bool ValidatePolicePlayerOwnership(native::IVehicle* playerVehicle);
    void ReleasePolicePlayerRequestState();
    bool ShouldRetainPolicePlayerPursuitMembership(native::IVehicle* playerVehicle);
    void ReconcilePolicePlayerPursuitMembership(native::IVehicle* playerVehicle);
    void EnforceFreeRoamArrests(DWORD now);
    float ArrestRewardHeat(const PursuitTargetContext& target);
    void RecordPlayerArrest(const PursuitTargetContext& target, float heat);
    void UpdateBustedAiRacerControl(DWORD now, bool debugArrest = false);

    CPolicePursuit m_pursuit;
    CPolicePursuitContinuation m_pursuitContinuation;
    PursuitState m_pursuitState;
    DWORD m_nextTelemetryAt = 0;
    bool m_leaveRequested = false;
    std::uint32_t m_leaveWorldGeneration = 0;
};
} // namespace cpa::runtime
