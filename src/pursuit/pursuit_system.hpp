#pragma once
#include "core/listeners.hpp"
#include "action/action_listener.hpp"
#include "pursuit/arrest_listener.hpp"
#include "world/world_listener.hpp"
#include <NFSMODSDK/Game.MW05/Race/RaceStatus.h>

#include "pursuit/backup/backup_component.hpp"
#include "pursuit/targeting_component.hpp"

#include "platform/sdk.hpp"

#include "player/police_player_context.hpp"
#include "pursuit/police_pursuit.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include <NFSMODSDK/Game.MW05/Pursuit/Pursuit.h>
#include "pursuit/pursuit_state.hpp"
#include "pursuit/pursuit_target.hpp"
#include "pursuit/roadblock_request.hpp"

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
    RoadblockRequest m_roadblocks;
    Listeners<IPoliceArrestListener> m_arrestListeners;

public:
    TargetingComponent* const pTargeting = &m_targeting;
    BackupComponent* const pBackup = &m_backup;
    RoadblockRequest* const pRoadblocks = &m_roadblocks;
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
        m_roadblocks.ResetWorld();
        // Native detach must remain in its safe post-AICopManager phase.
        if (previous)
        {
            m_targeting.m_targets.ResetTargets();
        }
    }

    void Reset();
    void ResetNativeRegistration();
    void OnVehicleForceStopOff(native::IVehicle* vehicle, std::uint32_t flags);
    void OnRacerDriveTaskUpdate(void* task, float dt);
    CPursuitSystem(const CPursuitSystem&) = delete;
    CPursuitSystem& operator=(const CPursuitSystem&) = delete;

    nfs::IPursuit GetPursuit(native::IPursuit* object) const
    {
        return nfs::IPursuit(object);
    }

    // Read-only observation; callers cannot mutate the participation state.
    PolicePursuitStatus ReadStatus() const
    {
        auto status = m_pursuit.m_session.ReadStatus();
        status.registeredPursuit = m_pursuit.GetNativePursuit();
        status.registeredVehicle = m_pursuit.GetRegisteredVehicle();
        return status;
    }
    bool IsSwitchingTarget() const
    {
        return m_pursuit.GetTargetSelector().IsInProgress();
    }
    nfs::IPursuit GetActivePursuit() const
    {
        return GetPursuit(ReadStatus().activePursuit);
    }
    const PursuitTargetContext* GetActiveTarget() const
    {
        return m_targeting.FindPursuitTarget(ReadStatus().activeTarget);
    }
    nfs::IPursuit GetRegisteredPursuit() const
    {
        return GetPursuit(m_pursuit.GetNativePursuit());
    }

    const CPolicePursuitContinuation& GetPursuitContinuation() const
    {
        return m_pursuit.m_continuation;
    }

    void ReleaseRaceArrests(const nfs::GRaceStatus& race);
    void RegisterActions();
    EAction StartPursuitAction() const { return m_startPursuitAction; }
    void OnActionStartPursuit(const ActionEvent& event);
    void OnActionsReset(const ActionSource& source) override;
    bool ConsumeStartPursuitRequest();
    void ClearStartPursuitRequest() { m_startPursuitRequested = false; }
    bool RefreshJoinRetry(DWORD now);
    void ReleaseResolvedRaceTarget();
    bool SelectFocus(native::ISimable* target);
    bool RequestJoin(
        native::IVehicle* playerVehicle, native::ISimable* playerSimable, const PursuitTargetContext& offender);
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
    bool ArePoliceRuntimeHooksActive();
    bool IsPolicePlayerMode(native::IVehicle** playerVehicleOut, native::ISimable** playerSimableOut);
    bool ClearPlayerLocalOffenderPursuitLink(native::IVehicle* playerVehicle);
    bool PreparePolicePlayerRequest(native::IVehicle* playerVehicle, native::ISimable* playerSimable);
    void SynchronizePolicePlayerPursuit(native::IVehicle* playerVehicle, DWORD now);
    void ResetBustedAiStopState();
    void FormatPoliceTargetLabel(const PursuitTargetContext& target, char* text, std::size_t size);
    bool IsPlayerPursuitPresentationActive();
    void UpdateController();
    void* OnFindInterface(void* interfaceList, void* handle);
    void AcceptNativePolicePlayerRegistration(
        native::IPursuit* pursuitTask,
        native::IVehicle* playerVehicle,
        bool nativeAddSucceeded
    );
    void OnRegisterPolicePlayerWithNewPursuitTask(native::IPursuit* pursuitTask, std::uint32_t nativeAddResult);
    void OnCopManagerUpdate(native::AICopManager* manager);
    void OnStartCopPursuit(native::IPursuitAI* self, native::AITarget* requestedTarget, native::ISimable* requestedSimable);
    void OnScriptSpawnCop(void* requestedElement, const char* vehicleName, bool inPursuit, bool roadBlock);
    bool PreparePlayerInterfaceHandles();

private:
    friend class TargetingComponent;
    void SelectCandidate(
        native::ISimable* target, std::uint32_t generation = 0)
    {
        m_pursuit.m_session.SelectCandidate(target, generation);
    }
    void BeginJoin(
        native::IVehicle* player, native::ISimable* target, std::uint32_t now, std::uint32_t generation = 0)
    {
        m_pursuit.m_session.BeginJoin(
            player, target, now, generation, m_pursuit.m_continuation.IsPending() || IsSwitchingTarget());
    }
    void FailJoin()
    {
        m_pursuit.m_session.FailJoin();
    }
    bool JoinExistingPursuitTarget(
        native::IVehicle* playerVehicle, native::ISimable* playerSimable, PursuitTargetContext& offender, DWORD now);
    void ResetParticipation()
    {
        m_pursuit.m_session.Reset(m_pursuit.m_continuation.IsPending() || IsSwitchingTarget());
    }
    CPolicePursuit& GetMutablePursuit()
    {
        return m_pursuit;
    }
    CPolicePursuitContinuation& GetMutableContinuation()
    {
        return m_pursuit.m_continuation;
    }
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
    void SuspendRuntimeIfPlayerVehicleReplaced();
    bool ShouldRetainPolicePlayerPursuitMembership(native::IVehicle* playerVehicle);
    void ReconcilePolicePlayerPursuitMembership(native::IVehicle* playerVehicle);
    void EnforceFreeRoamArrests(DWORD now);
    float GetArrestRewardHeat(const PursuitTargetContext& target);
    void RecordPlayerArrest(const PursuitTargetContext& target, float heat);
    void UpdateBustedAiRacerControl(DWORD now, bool debugArrest = false);

    CPolicePursuit m_pursuit;
    PursuitState m_pursuitState;
    DWORD m_nextTelemetryAt = 0;
    bool m_leaveRequested = false;
    std::uint32_t m_leaveWorldGeneration = 0;
};
} // namespace cpa::runtime
