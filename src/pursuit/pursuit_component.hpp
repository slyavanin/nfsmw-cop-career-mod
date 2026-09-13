#pragma once

#include "nfs/mw05/types.hpp"

#include "nfs/collision_filters.hpp"
#include "player/police_player.hpp"
#include "pursuit/police_pursuit.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/types/pursuit_state.hpp"
#include "pursuit/types/pursuit_target.hpp"
#include "runtime/police_player_lifecycle.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa
{
struct SPoliceConfiguration;
struct SPoliceHookState;
} // namespace cpa

namespace cpa::runtime
{
using PursuitTargetContext = PursuitTarget;

class AudioComponent;
class BackupComponent;
class CareerComponent;
class HudComponent;
class RaceComponent;
class TargetingComponent;

// Owns player identity, pursuit membership and world-transition cleanup.
// Coordinates the gameplay update in the native callback order.
class PursuitComponent final
{
public:
    PursuitComponent(
        void (*log)(const char*),
        const SPoliceConfiguration& config,
        const SPoliceHookState& hooks,
        AudioComponent& audio,
        BackupComponent& backup,
        CareerComponent& career,
        HudComponent& hud,
        RaceComponent& race,
        TargetingComponent& targeting
    );
    PursuitComponent(const PursuitComponent&) = delete;
    PursuitComponent& operator=(const PursuitComponent&) = delete;

    nfs::CPlayerBarrierFilter& BarrierFilter()
    {
        return m_barrierFilter;
    }

    const nfs::CPlayerBarrierFilter& BarrierFilter() const
    {
        return m_barrierFilter;
    }

    CPolicePlayerLifecycle& Lifecycle()
    {
        return m_lifecycle;
    }

    const CPolicePlayerLifecycle& Lifecycle() const
    {
        return m_lifecycle;
    }

    CPolicePlayer& Player()
    {
        return m_player;
    }

    const CPolicePlayer& Player() const
    {
        return m_player;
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

    PursuitState& State()
    {
        return m_pursuitState;
    }

    const PursuitState& State() const
    {
        return m_pursuitState;
    }

    void SynchronizePlayerPursuitSight();
    void DetachPlayerFromPursuit(bool preserveTargetSwitch = false);
    void Acquire(native::AITarget* target, native::ISimable* simable);
    void Clear(native::AITarget* target);
    native::ISimable* PlayerSimable();
    bool PolicePlayerDrivingSessionActive();
    bool PoliceRuntimeHooksActive();
    bool PolicePlayerMode(native::IVehicle** playerVehicleOut, native::ISimable** playerSimableOut);
    native::AICopManager* CopManager();
    bool ReadCopManagerPoliceRoster(native::AICopManager* manager, native::IVehicle*** data, int* capacity, int* count);
    bool ClearPlayerLocalOffenderPursuitLink(native::IVehicle* playerVehicle);
    bool PreparePolicePlayerRequest(native::IVehicle* playerVehicle, native::ISimable* playerSimable);
    void SynchronizePolicePlayerPursuit(native::IVehicle* playerVehicle, DWORD now);
    void ResetBustedAiStopState();
    void FormatPoliceTargetLabel(const PursuitTargetContext& target, char* text, std::size_t size);
    bool PlayerPursuitPresentationActive();
    void UpdateController();
    void* OnFindInterface(void* interfaceList, void* handle);
    void AcceptNativePolicePlayerRegistration(native::IPursuit* pursuitTask, native::IVehicle* playerVehicle, bool nativeAddSucceeded);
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
    bool IsVehicleInCopManagerPoliceRoster(native::AICopManager* manager, native::IVehicle* vehicle, int* rosterCount = nullptr);
    bool ValidatePolicePlayerOwnership(native::IVehicle* playerVehicle);
    void ReleasePolicePlayerRequestState();
    bool ShouldRetainPolicePlayerPursuitMembership(native::IVehicle* playerVehicle);
    void ReconcilePolicePlayerPursuitMembership(native::IVehicle* playerVehicle);
    void EnforceFreeRoamArrests(DWORD now);
    float ArrestRewardHeat(const PursuitTargetContext& target);
    void RecordPlayerArrest(const PursuitTargetContext& target, float heat);
    void UpdateBustedAiRacerControl(DWORD now, bool debugArrest = false);

    void (*m_log)(const char*);
    const SPoliceConfiguration& m_config;
    const SPoliceHookState& m_hooks;
    AudioComponent& m_audioComponent;
    BackupComponent& m_backupComponent;
    CareerComponent& m_careerComponent;
    HudComponent& m_hudComponent;
    RaceComponent& m_raceComponent;
    TargetingComponent& m_targetingComponent;

    nfs::CPlayerBarrierFilter m_barrierFilter;
    CPolicePlayerLifecycle m_lifecycle;
    CPolicePlayer m_player;
    CPolicePursuit m_pursuit;
    CPolicePursuitContinuation m_pursuitContinuation;
    PursuitState m_pursuitState;
};
} // namespace cpa::runtime
