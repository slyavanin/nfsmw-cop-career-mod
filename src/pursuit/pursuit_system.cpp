#include "platform/mw05/types.hpp"
#include "pursuit/pursuit_system.hpp"
#include "game/game.hpp"

#include "audio/sound_system.hpp"
#include "pursuit/backup/backup_component.hpp"
#include "career/career_system.hpp"
#include "career/frontend/police_milestones.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/code_patch.hpp"
#include "core/core_constants.hpp"
#include "core/numeric_constants.hpp"
#include "platform/platform_constants.hpp"
#include "platform/game_memory.hpp"
#include "platform/logger.hpp"
#include "game/game_hooks.hpp"
#include "game/police_hook_state.hpp"
#include "hud/hud_constants.hpp"
#include "hud/hud_system.hpp"
#include "pursuit/cop_manager.hpp"
#include "platform/mw05/native.hpp"
#include "pursuit/pursuit.hpp"
#include "race/race_status.hpp"
#include "audio/speech/sound_ai.hpp"
#include "vehicle/vehicle.hpp"
#include "pursuit/pursuit_constants.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/targeting_component.hpp"
#include "race/race_system.hpp"
#include "player/police_player_lifecycle.hpp"
#include "game/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace cpa::runtime
{
using nfs::CAICopManager;
using nfs::GRaceStatusView;
using nfs::IPursuitView;
using nfs::ISimableView;
using nfs::IVehicleAIView;
using nfs::IVehicleView;

using namespace cpa::hooks;

void CPursuitSystem::Reset()
{
    m_targeting.ResetRaceCopAssignments();
    g_pGame->pPlayer->Session().Reset();
    m_pursuit.Reset();
    g_pGame->pSound->Radio().Clear();
    g_pGame->pSound->Bullhorn().Clear();
    m_pursuit.GetSuspectObservations().Reset();
    g_pGame->pSound->PursuitMusic().Reset();
    m_pursuit.GetTargetSelector().Reset();
}

void CPursuitSystem::ResetNativeRegistration()
{
    g_pGame->pPlayer->Session().Reset();
    m_pursuit.ResetNativeRegistration();
}

void CPursuitSystem::SynchronizePlayerPursuitSight()
{
    native::IPursuit* pursuit = m_pursuit.NativePursuit();
    if (!g_pGame->pPlayer->PolicePlayer().GetPursuitAI().inPursuit || !g_pGame->pAI->GetPursuit(pursuit).IsValid())
    {
        return;
    }

    const bool playerObservation = g_pGame->pPlayer->PolicePlayer().GetPursuitAI().canSeeTarget;
    const auto nativePursuit = g_pGame->pAI->GetPursuit(pursuit);
    const bool nativeObservation = nativePursuit.IsPerpInSight();
    if (!playerObservation && !nativeObservation)
    {
        return;
    }

    // A normal AICop contributes its perception to this aggregate byte.
    // The player uses PlayerCar physics, so the stock AIPursuit update takes
    // a special local-player branch and never contributes that observation.
    // Mirror the complete positive-observation transaction. OnTask derives
    // mIsPerpInSight from mTimeSinceAnyCopSawPerp every tick, so writing
    // only the aggregate byte is immediately undone by native code.
    if (playerObservation && !nativePursuit.ReportPerpSighted())
    {
        return;
    }
    const bool restoredActiveChase = nativePursuit.RestoreActiveChase();
    if (!g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bPursuitSightSynchronized)
    {
        g_pGame->pPlatform->LogMessage("police-player target visibility synchronized with AIPursuit");
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bPursuitSightSynchronized = true;
    }
    if (restoredActiveChase)
    {
        g_pGame->pPlatform->LogMessage("police-player sight restored native pursuit from cooldown to active chase");
    }
}

void CPursuitSystem::DetachPlayerFromPursuit(bool preserveTargetSwitch)
{
    g_pGame->pPlayer->PolicePlayer().GetPursuitAI().SetNativePursuitRetention(false);
    if (!preserveTargetSwitch)
    {
        m_pursuit.GetTargetSelector().CancelSwitch();
    }
    native::IPursuit* pursuit = m_pursuit.NativePursuit();
    native::IVehicle* playerVehicle = g_pGame->pPlatform->pMemory->IsReadable(m_pursuit.RegisteredVehicle())
                                          ? m_pursuit.RegisteredVehicle()
                                          : g_pGame->pPlayer->PolicePlayer().GetVehicle();
    native::IVehicleAI* playerAi = g_pGame->pPlatform->pMemory->IsReadable(playerVehicle)
                                       ? g_pGame->pVehicles->GetVehicle(playerVehicle).GetAIVehiclePtr().
                                                  GetNativeObject()
                                       : nullptr;
    if (g_pGame->pAI->GetPursuit(pursuit).IsValid())
    {
        if (g_pGame->pAI->GetCopManager().ClearSupportRequestIf(pursuit))
        {
            g_pGame->pPlatform->LogMessage(
                "cancelled native reinforcement request " "before police-player pursuit detach"
            );
        }
    }
    if (g_pGame->pAI->GetPursuit(pursuit).IsValid() && g_pGame->pPlatform->pMemory->IsReadable(playerVehicle))
    {
        g_pGame->pAI->GetPursuit(pursuit).RemoveVehicle(playerVehicle);
    }
    if (g_pGame->pPlatform->pMemory->IsReadable(playerAi, game::layout::VehicleAiPursuit + sizeof(void*)) && game::Field
        <void*>(playerAi, game::layout::VehicleAiPursuit) == pursuit)
    {
        game::Field<void*>(playerAi, game::layout::VehicleAiPursuit) = nullptr;
    }
    if (m_pursuit.PlayerTarget())
    {
        g_pGame->pAI->GetTarget(m_pursuit.PlayerTarget()).Clear();
    }
    m_pursuit.NativePursuit() = nullptr;
    m_pursuit.RegisteredVehicle() = nullptr;
    g_pGame->pPlayer->Session().Reset();
    m_pursuit.NativeJoinFailed() = false;
    m_pursuit.JoinFailureUntil() = 0;
    g_pGame->pPlayer->PolicePlayer().GetPursuitAI().EndPursuit();
    g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bPursuitSightSynchronized = false;
    if (pursuit)
    {
        g_pGame->pPlatform->LogMessage("police player detached from AI racer pursuit");
    }
}

bool CPursuitSystem::CanLeavePursuit()
{
    return g_pGame->pPlayer->HasPoliceRole() && g_pGame->pWorld->IsAvailable() && !g_pGame->pWorld->IsLoading() &&
           g_pGame->pRace->GetStatus().IsFreeroam() && (
               g_pGame->pPlayer->Session().IsActive() || g_pGame->pPlayer->Session().IsJoining() ||
               m_pursuitContinuation.IsPending() || career::HasPendingMilestonePursuit());
}

bool CPursuitSystem::RequestLeavePursuit()
{
    if (!CanLeavePursuit())
    {
        return false;
    }
    m_leaveRequested = true;
    m_leaveWorldGeneration = g_pGame->pWorld->GetGeneration();
    return true;
}

bool CPursuitSystem::PoliceRuntimeHooksActive()
{
    return InterlockedCompareExchange(&m_pursuitState.m_bPoliceRuntimeActive, 0L, 0L) != 0 && g_pGame->pPlayer->
           Lifecycle().IsRuntimeActive() && g_pGame->pPlayer->HasPoliceRole() && g_pGame->pWorld->IsAvailable();
}

bool CPursuitSystem::PolicePlayerMode(native::IVehicle** playerVehicleOut, native::ISimable** playerSimableOut)
{
    int gate = mode_gate::Ready;
    if (!g_pGame->pPlatform->Configuration().m_bEnabled)
    {
        gate = mode_gate::Disabled;
    }
    if (!gate && !g_pGame->pPlayer->Lifecycle().IsCoreReady())
    {
        gate = mode_gate::CoreUnavailable;
    }

    native::ISimable* playerSimable = gate ? nullptr : g_pGame->pPlayer->GetSimable().GetNativeObject();
    if (!gate && !playerSimable)
    {
        gate = mode_gate::PlayerUnavailable;
    }
    const auto simable = g_pGame->pVehicles->GetSimable(playerSimable);
    const IVehicleView vehicle = simable.GetVehicle();
    native::IVehicle* playerVehicle = vehicle.GetNativeObject();
    if (!gate && !vehicle.IsValid())
    {
        gate = mode_gate::VehicleUnavailable;
    }
    if (!gate && !g_pGame->pPlayer->HasPoliceRole())
    {
        gate = mode_gate::NotPoliceRole;
    }

    if (gate != m_pursuitState.m_nLastModeGate && g_pGame->pPlatform->Configuration().m_bDebugLog)
    {
        switch (gate)
        {
        case mode_gate::Ready:
            g_pGame->pPlatform->LogMessage(
                g_pGame->pRace->RaceIsActive()
                    ? "mode check: police player role active in race"
                    : "mode check: police player role active in FREEROAM"
            );
            break;
        case mode_gate::Disabled:
            g_pGame->pPlatform->LogMessage("mode check: plugin disabled");
            break;
        case mode_gate::CoreUnavailable:
            g_pGame->pPlatform->LogMessage("mode check: core police hooks unavailable");
            break;
        case mode_gate::PlayerUnavailable:
            g_pGame->pPlatform->LogMessage("mode check: player simable unavailable");
            break;
        case mode_gate::VehicleUnavailable:
            g_pGame->pPlatform->LogMessage("mode check: player IVehicle unavailable");
            break;
        case mode_gate::NotPoliceRole:
            g_pGame->pPlatform->LogMessage("mode check: player has no police role in this session");
            break;
        }
        m_pursuitState.m_nLastModeGate = gate;
    }
    if (gate)
    {
        return false;
    }
    if (playerVehicleOut)
    {
        *playerVehicleOut = playerVehicle;
    }
    if (playerSimableOut)
    {
        *playerSimableOut = playerSimable;
    }
    return true;
}

bool CPursuitSystem::PlayerPursuitPresentationActive()
{
    if (!PoliceRuntimeHooksActive() || !g_pGame->pPlayer->Session().IsActive() || !g_pGame->pPlayer->PolicePlayer().
        GetPursuitAI().inPursuit)
    {
        return false;
    }

    native::IPursuit* pursuit = g_pGame->pPlayer->Session().activePursuit;
    if (!g_pGame->pAI->GetPursuit(pursuit).IsValid() || g_pGame->pAI->GetPursuit(pursuit).IsPerpBusted())
    {
        return false;
    }

    return !cpa::nfs::IsTerminalPursuitStatus(g_pGame->pAI->GetPursuit(pursuit).GetPursuitStatus());
}

void CPursuitSystem::UpdateController()
{
    g_pGame->RefreshWorld();
    if (m_leaveRequested)
    {
        if (g_pGame->pWorld->IsLoading() || m_leaveWorldGeneration != g_pGame->pWorld->GetGeneration())
        {
            m_leaveRequested = false;
        }
        else if (!g_pGame->pSound->IsGameAudioPaused())
        {
            m_leaveRequested = false;
            if (CanLeavePursuit())
            {
                career::CancelMilestonePursuit();
                m_pursuitContinuation.Reset();
                g_pGame->pSound->StopPolicePursuitMusic();
                g_pGame->pSound->Radio().Clear();
                g_pGame->pSound->Bullhorn().Clear();
                CancelOutgoingPolicePlayerPursuitRequest(g_pGame->pAI->GetCopManager().GetNativeObject());
                DetachPlayerFromPursuit();
                m_pursuit.FocusTarget() = nullptr;
                const bool pursuitKeyWasDown = m_pursuit.GetDetection().m_bPursuitKeyWasDown;
                m_pursuit.GetDetection() = {};
                m_pursuit.GetDetection().m_bPursuitKeyWasDown = pursuitKeyWasDown;
                m_pursuit.GetDetection().m_dwNextRequest =
                GetTickCount() + g_pGame->pPlatform->Configuration().m_dwPursuitRequestCooldown;
                m_pursuit.GetRequestTarget().Reset();
                g_pGame->pPlayer->PolicePlayer().GetPursuitAI().pursuitTarget = nullptr;
                g_pGame->pPlatform->LogMessage("player voluntarily left the freeroam pursuit");
            }
        }
    }
    const bool debugArrestKeyDown = (GetAsyncKeyState('Y') & platform::KeyDownMask) != 0;
    const bool debugArrestPressed = debugArrestKeyDown && !m_pursuitState.m_bDebugArrestKeyWasDown && !g_pGame->pSound->
                                    IsGameAudioPaused();
    // Sample even outside gameplay, so holding Y through a transition does
    // not arrest the next target when the driving session resumes.
    m_pursuitState.m_bDebugArrestKeyWasDown = debugArrestKeyDown;
    g_pGame->pWorld->Population().Update(
        g_pGame->pVehicles->GetSimable(g_pGame->pPlayer->GetSimable().GetNativeObject()).GetVehicle(),
        g_pGame->pPlatform->Configuration().m_bEnabled,
        g_pGame->pSound->IsGameAudioPaused(),
        GetTickCount()
    );
    const SPolicePlayerFrameContext frame = CapturePolicePlayerFrame();
    native::IVehicle* playerVehicle = frame.m_pVehicle;
    native::ISimable* playerSimable = frame.m_pSimable;
    const bool policeMode = frame.m_bPoliceRole;
    const bool drivingSessionActive = g_pGame->pPlayer->Lifecycle().ShouldRun(frame);
    if (frame.m_bLoading)
    {
        g_pGame->pRace->ClearFinishedVehicles();
    }
    else
    {
        g_pGame->pRace->UpdateFinishedVehicles(GetTickCount());
    }
    if (!drivingSessionActive)
    {
        if (frame.m_bLoading)
        {
            m_pursuit.ResetTargets();
            g_pGame->pRace->OnWorldUnloading();
        }
        else
        {
            EnforceFreeRoamArrests(GetTickCount());
        }
        const bool heldPoliceRole = g_pGame->pPlayer->Lifecycle().HoldsPoliceRole();
        if (g_pGame->pPlayer->Lifecycle().WasRaceActive())
        {
            if (!m_pursuitContinuation.IsPending() && (
                    g_pGame->pPlayer->Session().IsActive() || g_pGame->pPlayer->Session().IsJoining()))
            {
                m_targeting.SuspendPoliceRacePursuit(EPolicePursuitTransitionReason::RaceExited, GetTickCount());
            }
            else if (!m_pursuitContinuation.IsPending())
            {
                m_pursuitContinuation.Reset();
            }
            g_pGame->pPlayer->Lifecycle().SetRaceActive(false);
        }
        g_pGame->pPlayer->Lifecycle().Suspend();
        // This flag is consumed by AICopManager and SoundAI hooks that can
        // run at other points in the same frame. Drop it before touching
        // native activity state so neither hook can resurrect the outgoing
        // PlayerCar or pursuit while GRaceStatus is changing worlds.
        InterlockedExchange(&m_pursuitState.m_bPoliceRuntimeActive, 0L);
        g_pGame->pSound->StopPolicePursuitMusic(frame.m_bLoading || frame.m_bDrivingSessionActive);
        g_pGame->pSound->Radio().Clear();
        g_pGame->pSound->Bullhorn().Clear();
        g_pGame->pRace->Race().Reset();
        // Release only the current player's collision-mask lease.
        RestorePlayerBarrierFilter();
        m_targeting.RacerHeat().Reset();
        m_pursuit.GetDiagnostics().m_pBullhornFailure = nullptr;
        m_pursuit.GetDiagnostics().m_pRadioPromotedPursuit = nullptr;
        m_pursuit.GetDiagnostics().m_pRadioPromotionFailure = nullptr;
        g_pGame->pSound->SynchronizePlayerSoundAiRegistration(nullptr, nullptr, false);
        if (heldPoliceRole)
        {
            g_pGame->pSound->UpdatePlayerPoliceLights(g_pGame->pPlayer->PolicePlayer().GetLights().m_pVehicle, false);
            DetachPlayerFromPursuit();
            ReleasePolicePlayerRequestState();
            RestorePlayerBarrierFilter();
            m_pursuit.FocusTarget() = nullptr;
            m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
            m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
            m_pursuit.GetDetection().m_dwCandidateSince = 0;
            m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
            m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
            m_pursuit.GetDetection().m_bPursuitKeyWasDown = false;
            m_pursuit.GetDetection().m_dwNextRequest = 0;
            ResetBustedAiStopState();
            m_pursuit.PendingVehicle().Exchange(nullptr);
            g_pGame->pPlayer->PolicePlayer().GetPursuitAI().StartPatrol();
            if (m_pursuit.PlayerTarget())
            {
                g_pGame->pAI->GetTarget(m_pursuit.PlayerTarget()).Clear();
            }
            g_pGame->pPlayer->PolicePlayer().GetPursuitAI().pursuitTarget = m_pursuit.PlayerTarget();
            g_pGame->pPlayer->PolicePlayer().SetAIObject(nullptr);
            g_pGame->pPlayer->PolicePlayer().GetAttachable().Reset();
            g_pGame->pPlatform->LogMessage(
                policeMode ? "police-player runtime detached for world transition" : "police-player mode ended"
            );
        }
        g_pGame->pPlayer->Lifecycle().Detach();
        if (heldPoliceRole)
        {
            g_pGame->pPlayer->NotifyPolicePlayerDetached();
        }
        return;
    }
    if (g_pGame->pPlayer->PolicePlayer().IsBound() && !g_pGame->pPlayer->PolicePlayer().IsBoundTo(
            g_pGame->pVehicles->GetSimable(playerSimable).GetNativeObject(),
            g_pGame->pVehicles->GetVehicle(playerVehicle).GetNativeObject()
        ))
    {
        InterlockedExchange(&m_pursuitState.m_bPoliceRuntimeActive, 0L);
        g_pGame->pSound->StopPolicePursuitMusic(true);
        // Keep the old COM identity exposed until both native activities have
        // detached from the outgoing PlayerCar.
        g_pGame->pSound->SynchronizePlayerSoundAiRegistration(nullptr, nullptr, false);
        g_pGame->pSound->Radio().Clear();
        g_pGame->pSound->Bullhorn().Clear();
        m_pursuit.GetDiagnostics().m_pBullhornFailure = nullptr;
        m_targeting.RacerHeat().Reset();
        ReleasePolicePlayerRequestState();
        g_pGame->pPlayer->PolicePlayer().GetAttachable().Reset();
        g_pGame->pPlayer->PolicePlayer().SetAIObject(nullptr);
    }
    native::SimObject* playerAiComObject = g_pGame->pPlatform->pMemory->
                                                    IsReadable(playerVehicle, game::layout::ComObjectSize)
                                               ? *reinterpret_cast<native::SimObject**>(
                                                   reinterpret_cast<std::uint8_t*>(playerVehicle) + sizeof(void*))
                                               : nullptr;
    g_pGame->pPlayer->PolicePlayer().SetAIObject(
        g_pGame->pPlatform->pMemory->IsReadable(playerAiComObject) ? playerAiComObject : nullptr
    );
    if (!ValidatePolicePlayerOwnership(playerVehicle))
    {
        InterlockedExchange(&m_pursuitState.m_bPoliceRuntimeActive, 0L);
        g_pGame->pPlayer->Lifecycle().Suspend();
        g_pGame->pSound->StopPolicePursuitMusic();
        g_pGame->pSound->SynchronizePlayerSoundAiRegistration(nullptr, nullptr, false);
        g_pGame->pSound->UpdatePlayerPoliceLights(g_pGame->pPlayer->PolicePlayer().GetLights().m_pVehicle, false);
        return;
    }
    const bool policeArrestRace = g_pGame->pRace->PoliceArrestRaceActive();
    const bool raceFeatures = g_pGame->pRace->PoliceRaceFeaturesEnabled() || policeArrestRace;
    if (g_pGame->pPlayer->Lifecycle().WasRaceActive() && !policeArrestRace)
    {
        const bool suspended = m_targeting.SuspendPoliceRacePursuit(
            EPolicePursuitTransitionReason::RaceExited,
            GetTickCount()
        );
        if (suspended)
        {
            g_pGame->pSound->StopPolicePursuitMusic(true);
            g_pGame->pSound->Radio().Clear();
            g_pGame->pSound->Bullhorn().Clear();
            DetachPlayerFromPursuit();
            g_pGame->pSound->UpdatePlayerPoliceLights(g_pGame->pPlayer->PolicePlayer().GetLights().m_pVehicle, false);
        }
        g_pGame->pPlayer->Lifecycle().Suspend();
    }
    const bool firstBinding = g_pGame->pPlayer->Lifecycle().BeginBinding(playerSimable, playerVehicle);
    if (firstBinding)
    {
        m_targeting.RacerHeat().Reset();
        // A results screen suspends the binding without replacing the world.
        // Preserve arrested vehicles only while their world references still resolve.
        // Loading clears the cache above, so recycled pointers cannot inherit
        // an arrest from the previous world.
        int retainedCount = 0;
        for (int index = 0; index < m_pursuit.TargetCount(); ++index)
        {
            auto target = m_pursuit.GetTargets()[index];
            if (target.arrestedInFreeRoam && m_targeting.IsTargetPresentInWorld(target))
            {
                m_pursuit.GetTargets()[retainedCount++] = target;
            }
        }
        for (int index = retainedCount; index < m_pursuit.TargetCount(); ++index)
        {
            m_pursuit.GetTargets()[index] = {};
        }
        m_pursuit.TargetCount() = retainedCount;
        m_pursuit.FocusTarget() = nullptr;
        m_pursuit.NextRetargetTime() = 0;
        m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
        m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
        m_pursuit.GetDetection().m_dwCandidateSince = 0;
        m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
        m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
        m_pursuit.GetDetection().m_bPursuitKeyWasDown = false;
        m_pursuit.GetDetection().m_dwNextRequest = 0;
        m_pursuit.PendingVehicle().Exchange(nullptr);
        g_pGame->pPlayer->NotifyPolicePlayerBindingStarted();
        if (g_pGame->pRace->GetStatus().IsFreeroam() && m_pursuitContinuation.IsSuspended())
        {
            m_pursuitContinuation.BeginResolve(g_pGame->pWorld->GetGeneration(), GetTickCount());
        }
        g_pGame->pPlatform->LogMessage("police-player mode active");
    }
    // Collision filtering is a police-player capability in every race.
    // Rework's pursuit-race switch controls race features, not barriers.
    if (g_pGame->pRace->RaceIsActive())
    {
        ApplyPlayerBarrierFilter();
    }
    else
    {
        RestorePlayerBarrierFilter();
    }
    g_pGame->pPlayer->Lifecycle().EnterPatrol();
    g_pGame->pPlayer->Lifecycle().SetRaceActive(policeArrestRace);
    InterlockedExchange(&m_pursuitState.m_bTransitionCleanupComplete, 0L);
    InterlockedExchange(&m_pursuitState.m_bPoliceRuntimeActive, 1L);

    const DWORD now = GetTickCount();
    const bool playerPrepared = PreparePolicePlayerRequest(playerVehicle, playerSimable);
    g_pGame->pSound->SynchronizePlayerSoundAiRegistration(playerVehicle, playerSimable, playerPrepared);
    SynchronizePolicePlayerPursuit(playerVehicle, now);
    const bool refreshDue = static_cast<LONG>(m_pursuit.NextRetargetTime() - now) <= 0;
    if (refreshDue)
    {
        m_pursuit.NextRetargetTime() = now + g_pGame->pPlatform->Configuration().m_dwRetargetInterval;
        if (raceFeatures)
        {
            m_targeting.RefreshPursuitTargets(playerVehicle, playerSimable);
        }
        else
        {
            m_targeting.RefreshFreeRoamTargets(playerVehicle, playerSimable);
        }
        m_targeting.SynchronizeRacerHeat();
    }

    const bool continuingPursuit = !policeArrestRace && m_targeting.UpdateContinuedPursuit(
                                       playerVehicle,
                                       playerSimable,
                                       now
                                   );
    m_targeting.UpdatePursuitTargetSelection(playerVehicle, playerSimable, policeArrestRace, now);
    UpdateBustedAiRacerControl(now, debugArrestPressed);
    if (policeArrestRace)
    {
        m_targeting.ObservePoliceRacePursuitContinuation();
        const bool raceFinalized = g_pGame->pRace->UpdatePoliceRaceObjective(playerVehicle, playerSimable, now);
        m_pursuit.GetDetection().m_pSpeedingCandidate = nullptr;
        m_pursuit.GetDetection().m_nCandidateWorldGeneration = 0;
        m_pursuit.GetDetection().m_dwCandidateSince = 0;
        m_pursuit.GetDetection().m_pAcceptedOffender = nullptr;
        m_pursuit.GetDetection().m_nAcceptedWorldGeneration = 0;
        if (raceFinalized)
        {
            InterlockedExchange(&m_pursuitState.m_bPoliceRuntimeActive, 0L);
            return;
        }
    }
    else
    {
        if (g_pGame->pRace->Race().GetRules().IsActive())
        {
            g_pGame->pRace->Race().Reset();
        }
        if (!continuingPursuit)
        {
            m_targeting.UpdateSpeedingRacerDetection(playerVehicle, playerSimable, now);
        }
    }
    g_pGame->pSound->UpdatePlayerPoliceLights(playerVehicle, g_pGame->pSound->PolicePlayerEmergencyEquipmentActive());
    if (refreshDue)
    {
        native::ISimable* racer = raceFeatures ? m_targeting.SelectStableRacer(playerVehicle) : m_pursuit.FocusTarget();
        m_targeting.RetargetAllCops(playerVehicle, playerSimable, racer);
        SynchronizePolicePlayerPursuit(playerVehicle, now);
        // AddVehicle changes the target's native contingent immediately.
        m_targeting.RefreshNativePursuitState();
    }
    m_targeting.UpdatePlayerPursuitObservation(now);
    if (refreshDue)
    {
        LogPlayerPursuitTelemetry(now);
    }
    g_pGame->pSound->SynchronizePoliceRadioContext();
    g_pGame->pSound->SynchronizePolicePursuitMusic(playerVehicle, policeArrestRace);
    g_pGame->pSound->SynchronizePoliceBullhorn(playerVehicle, now);
    g_pGame->pSound->SynchronizeSuspectObservations(now);
    if (g_pGame->pPlayer->Session().IsActive() || g_pGame->pPlayer->Session().IsJoining() || m_pursuitContinuation.
        IsJoinPending())
    {
        g_pGame->pPlayer->Lifecycle().EnterPursuit();
    }
    else
    {
        g_pGame->pPlayer->Lifecycle().EnterPatrol();
    }
}

void CPursuitSystem::OnSetCopGoal(
    native::IPursuitAI* self,
    native::AITarget* requestedTarget,
    native::ISimable* requestedSimable
)
{
    native::IVehicle* playerVehicle = nullptr;
    native::ISimable* playerSimable = nullptr;
    if (!PolicePlayerMode(&playerVehicle, &playerSimable))
    {
        g_pGame->pPlatform->Hooks().m_pSetCopGoal(self, requestedTarget, requestedSimable);
        return;
    }
    // Native StartPursuit gives AITarget precedence over the simable argument.
    native::ISimable* candidate = requestedTarget
                                      ? g_pGame->pAI->GetTarget(requestedTarget).GetSimable()
                                      : requestedSimable;
    if (candidate != playerSimable)
    {
        g_pGame->pPlatform->Hooks().m_pSetCopGoal(self, requestedTarget, requestedSimable);
        return;
    }
    const IVehicleAIView copAi = g_pGame->pAI->GetPursuitAI(self).GetVehicleAI();
    // Reject enforcement against a fellow officer without changing native
    // membership inside StartPursuit. Regular target repair releases completed
    // pursuits after the native assignment callback has returned.
    if (copAi.GetPursuit().IsValid())
    {
        return;
    }

    // A personal target can be waiting for AICopManager to register this unit.
    // Absence of membership must not cancel that pending assignment.
    native::ISimable* currentTarget = copAi.GetTarget().GetSimable();
    if (currentTarget && currentTarget != playerSimable && m_targeting.IsUsableRacer(currentTarget))
    {
        const auto* tracked = m_targeting.FindPursuitTarget(currentTarget);
        const auto targetPursuit = g_pGame->pAI->GetPursuit(tracked ? tracked->pursuit : nullptr);
        const bool completed = tracked && (tracked->arrestedInFreeRoam || (
                                               targetPursuit.IsValid() && targetPursuit.GetTargetSimable() ==
                                               currentTarget && nfs::IsCompletedPursuit(
                                                   targetPursuit.GetPursuitStatus(),
                                                   targetPursuit.IsPerpBusted()
                                               )));
        if (!completed)
        {
            return;
        }
    }
    if (copAi.StartPatrol())
    {
        copAi.GetVehicle().SetPoliceLights(false);
    }
}

void CPursuitSystem::OnScriptSpawnCop(void* requestedElement, const char* vehicleName, bool inPursuit, bool roadBlock)
{
    native::IVehicle* playerVehicle = nullptr;
    native::ISimable* playerSimable = nullptr;
    if (PolicePlayerMode(&playerVehicle, &playerSimable) && requestedElement == playerSimable)
    {
        native::ISimable* racer = m_targeting.SelectStableRacer(playerVehicle);
        if (racer)
        {
            requestedElement = racer;
        }
    }
    g_pGame->pPlatform->Hooks().m_pScriptSpawnCop(requestedElement, vehicleName, inPursuit, roadBlock);
    if (roadBlock && g_pGame->pPlayer->Session().IsActive() && requestedElement == g_pGame->pPlayer->Session().
        activeTarget && g_pGame->pAI->GetPursuit(g_pGame->pPlayer->Session().activePursuit).IsValid())
    {
        g_pGame->pSound->Radio().QueueRoadblockReport(g_pGame->pPlayer->Session().activePursuit, GetTickCount());
        g_pGame->pPlatform->LogMessage("roadblock spawned; native RoadblockFlow report queued");
    }
}

void CPursuitSystem::LogPlayerPursuitTelemetry(DWORD now)
{
    if (static_cast<LONG>(g_pGame->pHUD->Hud().GetState().m_dwNextTelemetry - now) > 0)
    {
        return;
    }
    g_pGame->pHUD->Hud().GetState().m_dwNextTelemetry = now + kPursuitTelemetryRefreshMs;

    native::IPursuit* pursuit = m_pursuit.NativePursuit();
    int vehicles = -1;
    int participants = -1;
    int sight = -1;
    int cooldown = -1;
    int cooldownRemainingMs = -1;
    int pursuitState = -1;
    int perpBusted = -1;
    int canShowBusted = -1;
    int arrestProgressPermille = -1;
    int liveCopCount = -1;
    int dispatchedHudCount = -1;
    int backupCountdownMs = -1;
    int managerRosterCount = -1;
    int managerActiveCount = -1;
    int managerMaximumCount = -1;
    int managerSupportRequest = -1;
    int soundPursuitState = -1;
    int soundNearestCopDecimeters = -1;
    int soundObservationCount = -1;
    int soundPerpSpeedMph = -1;
    native::SoundAI* soundAi = nullptr;
    void* managerSupportPursuit = nullptr;
    const auto manager = g_pGame->pAI->GetCopManager(g_pGame->pAI->GetCopManager().GetNativeObject());
    managerActiveCount = manager.GetActivePoliceCount();
    managerMaximumCount = manager.GetMaximumPoliceCount();
    managerSupportRequest = manager.GetSupportRequestCount();
    managerSupportPursuit = manager.GetSupportRequestPursuit();
    g_pGame->pAI->ReadPoliceRoster(manager.GetNativeObject(), nullptr, nullptr, &managerRosterCount);
    const bool rosterContainsPlayer = IsVehicleInCopManagerPoliceRoster(
        manager.GetNativeObject(),
        m_pursuit.RegisteredVehicle(),
        nullptr
    );
    const auto soundState = g_pGame->pSound->pSpeech->ReadRuntimeState(g_pGame->pSound->PlayerVoice().Activity());
    if (soundState.readable && g_pGame->pPlatform->pMemory->IsReadable(
            soundState.primary,
            game::layout::SoundAiPursuitState + sizeof(int)
        ))
    {
        soundAi = soundState.primary;
        soundPursuitState = soundState.pursuitState;
        soundNearestCopDecimeters = static_cast<int>(game::Field<float>(
                                                         soundAi,
                                                         game::layout::SoundAiNearestCopDistance
                                                     ) * kDiagnosticDecimetersPerMeter);
        soundObservationCount = game::Field<std::uint16_t>(soundAi, game::layout::SoundAiCopObservationCount);
        soundPerpSpeedMph = static_cast<int>(game::Field<float>(soundAi, game::layout::SoundAiPerpSpeedMph));
    }
    native::ISimable* nativeTarget = nullptr;
    if (g_pGame->pAI->GetPursuit(pursuit).IsValid())
    {
        if (g_pGame->pPlatform->pMemory->IsReadable(pursuit, game::layout::PursuitNativePoliceCount + sizeof(int)))
        {
            vehicles = g_pGame->pAI->GetPursuit(pursuit).GetNumCops();
            participants = game::Field<int>(pursuit, game::layout::PursuitNativePoliceCount);
            cooldownRemainingMs = static_cast<int>(game::Field<float>(
                                                       pursuit,
                                                       game::layout::PursuitCooldownSecondsRemaining
                                                   ) * kDiagnosticFractionScale);
            pursuitState = static_cast<int>(g_pGame->pAI->GetPursuit(pursuit).GetPursuitStatus());
        }
        if (g_pGame->pPlatform->pMemory->IsReadable(pursuit, game::layout::PursuitPerpInSight + sizeof(std::uint8_t)))
        {
            sight = game::Field<std::uint8_t>(pursuit, game::layout::PursuitPerpInSight) ? 1 : 0;
            cooldown = g_pGame->pAI->GetPursuit(pursuit).IsInCooldown() ? 1 : 0;
            perpBusted = g_pGame->pAI->GetPursuit(pursuit).IsPerpBusted() ? 1 : 0;
        }
        nativeTarget = g_pGame->pAI->GetTarget(
            g_pGame->pAI->GetPursuit(pursuit).GetTarget().GetNativeObject()
        ).GetSimable();
        canShowBusted = g_pGame->pAI->GetPursuit(pursuit).PursuitMeterCanShowBusted() ? 1 : 0;
        arrestProgressPermille = static_cast<int>(
            g_pGame->pAI->GetPursuit(pursuit).GetArrestProgress() * kDiagnosticFractionScale);
        liveCopCount = g_pGame->pAI->GetPursuit(pursuit).GetNumCops();
        dispatchedHudCount = g_pGame->pAI->GetPursuit(pursuit).GetNumCopsRemainingInWave();
        backupCountdownMs = static_cast<int>(m_backup.BackupCountdownSeconds(pursuit) * kDiagnosticFractionScale);
    }

    static constexpr std::size_t kLineCapacity = 896;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "pursuit memory: pursuit=%p target=%p focus=%p " "vehicles=%ld participants=%ld sight=%ld cooldown=%ld "
        "cooldownRemainingMs=%ld state=%ld perpBusted=%ld " "liveCops=%ld dispatchedHud=%ld backupCountdownMs=%ld "
        "adapterPursuit=%ld " "canSee=%ld engaged=%ld bustAllowed=%ld " "arrestProgressPermille=%ld managerRoster=%ld "
        "managerActive=%ld managerMaximum=%ld " "managerSupport=%ld/%p " "sound=%p soundState=%ld nearestCopDm=%ld "
        "observations=%ld perpSpeedMph=%ld " "rosterContainsPlayer=%ld " "minimapPass=%ld",
        pursuit,
        nativeTarget,
        m_pursuit.FocusTarget(),
        vehicles,
        participants,
        sight,
        cooldown,
        cooldownRemainingMs,
        pursuitState,
        perpBusted,
        liveCopCount,
        dispatchedHudCount,
        backupCountdownMs,
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().inPursuit ? 1 : 0,
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().canSeeTarget ? 1 : 0,
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().withinEngagementRadius ? 1 : 0,
        canShowBusted,
        arrestProgressPermille,
        managerRosterCount,
        managerActiveCount,
        managerMaximumCount,
        managerSupportRequest,
        managerSupportPursuit,
        soundAi,
        soundPursuitState,
        soundNearestCopDecimeters,
        soundObservationCount,
        soundPerpSpeedMph,
        rosterContainsPlayer ? 1 : 0,
        g_pGame->pHUD->State().m_bInsideMinimapTick ? 1 : 0
    );
    g_pGame->pPlatform->LogMessage(line);
}

void CPursuitSystem::CancelOutgoingPolicePlayerPursuitRequest(native::AICopManager* manager)
{
    native::IVehicle* pending = m_pursuit.PendingVehicle().Exchange(nullptr);
    native::IVehicle* inFlight = m_pursuit.RequestInFlightVehicle();
    m_pursuit.RequestInFlightVehicle() = nullptr;

    const auto copManager = g_pGame->pAI->GetCopManager(manager);
    if (!copManager.IsValid())
    {
        return;
    }

    native::IVehicle* request = copManager.GetPursuitRequestVehicle();
    const bool requestBelongsToPlayer =
    request && ((pending && request == pending) || (inFlight && request == inFlight) || (
                    g_pGame->pPlayer->PolicePlayer().GetVehicle() && request == g_pGame->pPlayer->PolicePlayer().
                    GetVehicle()) || (m_pursuit.RegisteredVehicle() && request == m_pursuit.RegisteredVehicle()));
    if (requestBelongsToPlayer)
    {
        copManager.ClearPursuitRequestVehicleIf(request);
        g_pGame->pPlatform->LogMessage("cancelled outgoing PlayerCar pursuit request " "before world transition");
    }
}

void CPursuitSystem::CompletePoliceWorldTransitionCleanup()
{
    if (InterlockedCompareExchange(&m_pursuitState.m_bTransitionCleanupComplete, 1L, 0L) != 0)
    {
        return;
    }

    const bool hadSoundRegistration = g_pGame->pSound->PlayerVoice().IsRegistered();
    const bool hadPursuitRegistration = m_pursuit.NativePursuit() || m_pursuit.RegisteredVehicle();

    // This method is called only after the stock AICopManager::Update has
    // returned. Mutating SoundAI's attachment/voice-actor containers while
    // that update is walking them can invalidate its iterator and crash.
    g_pGame->pSound->SynchronizePlayerSoundAiRegistration(nullptr, nullptr, false);
    if (hadPursuitRegistration)
    {
        DetachPlayerFromPursuit();
    }

    g_pGame->pSound->Radio().Clear();
    g_pGame->pSound->Bullhorn().Clear();
    if (hadSoundRegistration || hadPursuitRegistration)
    {
        g_pGame->pPlatform->LogMessage(
            "police-player native activities detached " "after AICopManager world-transition update"
        );
    }
}

void CPursuitSystem::ApplyPlayerBarrierFilter()
{
    if (!g_pGame->pPlatform->Configuration().m_bIgnoreTrackBarriers)
    {
        RestorePlayerBarrierFilter();
        return;
    }
    const auto race = g_pGame->pRace->GetStatus();
    if (!m_pursuitState.m_bBarrierFilterSupported || !race.IsRaceTimerRunning() || !race.GetParameters())
    {
        return;
    }
    g_pGame->pPhysics->pPlayerBarriers->Apply(
        g_pGame->pVehicles->GetSimable(g_pGame->pPlayer->GetSimable().GetNativeObject())
    );
}

void CPursuitSystem::RestorePlayerBarrierFilter()
{
    g_pGame->pPhysics->pPlayerBarriers->Restore(
        g_pGame->pVehicles->GetSimable(g_pGame->pPlayer->GetSimable().GetNativeObject())
    );
}

SPolicePlayerFrameContext CPursuitSystem::CapturePolicePlayerFrame()
{
    SPolicePlayerFrameContext frame{};
    frame.m_bPoliceRole = PolicePlayerMode(&frame.m_pVehicle, &frame.m_pSimable);
    const GRaceStatusView raceStatus = g_pGame->pRace->GetStatus();
    frame.m_bLoading = g_pGame->pWorld->IsLoading();
    frame.m_bFreeroam = raceStatus.IsFreeroam();
    frame.m_bRaceActive = raceStatus.IsRacing();
    bool raceGameplayReady = true;
    if (frame.m_bRaceActive)
    {
        native::GRaceParameters* const event = raceStatus.GetParameters();
        if (g_pGame->pRace->State().m_pRaceStartEvent != event)
        {
            g_pGame->pRace->State().m_pRaceStartEvent = event;
            g_pGame->pRace->State().m_bRaceGameplayReady = false;
            g_pGame->pRace->State().m_bRaceStartDeferredLogged = false;
        }
        if (!g_pGame->pRace->State().m_bRaceGameplayReady && raceStatus.IsRaceTimerRunning())
        {
            g_pGame->pRace->State().m_bRaceGameplayReady = true;
            static constexpr std::size_t kLineCapacity = 224;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "native race timer started; police runtime enabled after pre-race NIS: mode=%ld pursuitRaces=%ld",
                raceStatus.GetRaceType(),
                g_pGame->pPlatform->Configuration().m_bReworkPursuitRacesEnabled ? 1L : 0L
            );
            g_pGame->pPlatform->LogMessage(line);
        }
        raceGameplayReady = g_pGame->pRace->State().m_bRaceGameplayReady;
        if (!raceGameplayReady && !g_pGame->pRace->State().m_bRaceStartDeferredLogged)
        {
            g_pGame->pPlatform->LogMessage("police runtime deferred until pre-race NIS and countdown complete");
            g_pGame->pRace->State().m_bRaceStartDeferredLogged = true;
        }
    }
    else
    {
        g_pGame->pRace->State().m_pRaceStartEvent = nullptr;
        g_pGame->pRace->State().m_bRaceGameplayReady = false;
        g_pGame->pRace->State().m_bRaceStartDeferredLogged = false;
    }
    frame.m_bDrivingSessionActive = frame.m_bPoliceRole && g_pGame->pWorld->IsAvailable() && raceGameplayReady;
    return frame;
}

bool CPursuitSystem::IsVehicleInCopManagerPoliceRoster(
    native::AICopManager* manager,
    native::IVehicle* vehicle,
    int* rosterCount
)
{
    const auto roster = g_pGame->pAI->GetCopManager(manager).GetPoliceVehicleRoster();
    if (!g_pGame->pPlatform->pMemory->IsReadable(vehicle) || !roster.IsValid())
    {
        if (rosterCount)
        {
            *rosterCount = -1;
        }
        return false;
    }
    if (rosterCount)
    {
        *rosterCount = roster.GetCount();
    }
    return roster.Contains(vehicle);
}
} // namespace cpa::runtime
