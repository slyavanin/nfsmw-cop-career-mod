#include <NFSMODSDK/Game.MW05/Vehicle/VehicleInterfaceHandles.h>
#include "platform/logger.hpp"
#include "pursuit/pursuit_system.hpp"
#include "game/game.hpp"
#include "platform/sdk.hpp"

#include "audio/sound_system.hpp"
#include "pursuit/backup/backup_component.hpp"
#include "career/career_system.hpp"
#include "game/game_hooks.hpp"
#include "game/police_hook_state.hpp"
#include "ui/hud/hud_constants.hpp"
#include "ui/hud/hud_system.hpp"
#include <NFSMODSDK/Game.MW05/Pursuit/CopManager.h>
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Pursuit/Pursuit.h>
#include "pursuit/police_pursuit_intro.hpp"
#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>
#include "pursuit/pursuit_constants.hpp"
#include "pursuit/targeting_component.hpp"
#include "race/race_system.hpp"
#include "game/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace cpa::runtime
{
using nfs::CAICopManager;
using nfs::IPursuit;
using nfs::ISimable;
using nfs::IVehicleAI;
using nfs::IVehicle;
using nfs::PursuitStatus;

using namespace cpa::hooks;

bool CPursuitSystem::ClearPlayerLocalOffenderPursuitLink(native::IVehicle* playerVehicle)
{
    const auto playerAi = g_pGame->pVehicles->GetVehicle(playerVehicle).GetAIVehiclePtr();
    bool changed = false;
    if (!playerAi.ClearPursuitLink(changed))
    {
        return false;
    }

    // AIVehicleHuman::mPursuit is part of the local-player perpetrator path.
    // LocalPlayer interprets any task published here as a pursuit *against*
    // PlayerCar and applies the stock busted input lock. Police membership is
    // represented independently by AIPursuit::AddVehicle and the sidecar
    // IPursuitAI, so a police PlayerCar must keep this offender-only link null.
    if (changed)
    {
        NFSLog(
            "cleared LocalPlayer offender pursuit link; " "native police membership retained"
        );
    }
    return playerAi.GetPursuit().GetNativeObject() == nullptr;
}

bool CPursuitSystem::PreparePolicePlayerRequest(native::IVehicle* playerVehicle, native::ISimable* playerSimable)
{
    native::AICopManager* manager = g_pGame->pAI->GetCopManager().GetNativeObject();
    if (!manager || !g_pGame->pPlatform->pMemory->IsReadable(playerVehicle) || !g_pGame->pPlatform->pMemory->IsReadable(
            playerSimable
        ))
    {
        return false;
    }
    if (IsVehicleInCopManagerPoliceRoster(manager, playerVehicle))
    {
        NFSLog(
            "unsafe PlayerCar AI-roster ownership detected; " "police pursuit request rejected"
        );
        return false;
    }
    const CVehicle playerTransport(playerVehicle);
    const bool firstPreparation = !g_pGame->pPlayer->GetPolicePlayer().IsBound();
    if (g_pGame->pPlayer->GetPolicePlayer().IsBound() && !g_pGame->pPlayer->GetPolicePlayer().IsBoundTo(
            playerTransport
        ))
    {
        ReleasePolicePlayerRequestState();
    }

    // Never call AICopManager::OnAttached for PlayerCar. Although that is
    // the native path for AICopCar, it also inserts the local IVehicle into
    // mIVehicleList. The manager then runs AI ownership/activation methods
    // on it during Update, hiding the rendered car and disabling player
    // control. The pursuit-request branch consumes mPursuitRequestVehicle
    // directly and does not require roster membership.
    if (!m_pursuit.GetRequestTarget().BindOwner(playerSimable))
    {
        NFSLogError("failed to construct dedicated native police pursuit target");
        return false;
    }
    g_pGame->pPlayer->GetPolicePlayer().Bind(
        playerTransport,
        g_pGame->pPlayer->GetPolicePlayer().GetAIObject()
    );
    m_pursuit.GetPlayerTarget() = m_pursuit.GetRequestTarget().GetNativeObject();
    g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().pursuitTarget = m_pursuit.GetPlayerTarget();
    if (firstPreparation)
    {
        NFSLog(
            "PlayerCar prepared with dedicated native pursuit target " "outside AICopManager AI-owned roster"
        );
    }
    return true;
}

void CPursuitSystem::SynchronizePolicePlayerPursuit(native::IVehicle* playerVehicle, DWORD now)
{
    if (!ClearPlayerLocalOffenderPursuitLink(playerVehicle))
    {
        static constexpr std::size_t kLineCapacity = 128;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "failed to isolate LocalPlayer from offender pursuit state: vehicle=%p vtable=%p",
            playerVehicle,
            g_pGame->pPlatform->pMemory->IsReadable(playerVehicle) ? *reinterpret_cast<void**>(playerVehicle) : nullptr
        );
        NFSLogError(line);
        return;
    }
    native::IPursuit* nativePursuit = m_pursuit.GetRegisteredVehicle() == playerVehicle && GetRegisteredPursuit().IsValid()
        ? m_pursuit.GetNativePursuit()
        : nullptr;

    auto pursuitView = GetPursuit(nativePursuit);
    // The native participant callback may already have ended membership.
    // Publish the arrest before the branch below drops its last reference.
    if (nativePursuit && (pursuitView.IsPerpBusted() || pursuitView.GetPursuitStatus() == PursuitStatus::Busted))
    {
        g_pGame->pSound->SynchronizePoliceRadioContext();
    }

    if (m_pursuit.HasNativeJoinFailed() && ReadStatus().IsJoining())
    {
        auto& selector = m_pursuit.GetTargetSelector();
        native::ISimable* previousTarget = selector.IsInProgress() ? selector.GetPreviousTarget() : nullptr;
        if (m_pursuit.GetPlayerTarget())
        {
            g_pGame->pAI->GetTarget(m_pursuit.GetPlayerTarget()).Clear();
        }
        g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().StartPatrol();
        m_pursuit.SetRegistration(nullptr, nullptr);
        FailJoin();
        m_pursuit.GetJoinFailureUntil() = now + kPursuitJoinFailureHudMs;
        m_pursuit.HasNativeJoinFailed() = false;
        selector.CancelSwitch();
        if (previousTarget)
        {
            m_targeting.RestorePreviousPursuitTarget(
                playerVehicle,
                g_pGame->pPlayer->GetSimable().GetNativeObject(),
                previousTarget,
                g_pGame->pRace->IsPoliceArrestRaceActive()
            );
        }
        NFSLog(
            previousTarget
                ? "native target join failed; previous police pursuit restoration dispatched"
                : "native police-player pursuit join failed"
        );
        return;
    }

    // Joining an existing racer pursuit does not pass through the new-task
    // callsite. Resolve it from the selected offender after the manager's
    // stock update. Store it in the police-player session, never in
    // AIVehicleHuman::mPursuit (that field drives LocalPlayer's busted path).
    if (!pursuitView.IsValid() && ReadStatus().IsJoining())
    {
        native::IVehicle* targetVehicle =
            g_pGame->pVehicles->FindVehicle(g_pGame->pVehicles->GetSimable(ReadStatus().candidateTarget))
                .GetNativeObject();
        native::IVehicleAI* targetAi = g_pGame->pPlatform->pMemory->IsReadable(targetVehicle)
                                           ? g_pGame->pVehicles->GetVehicle(targetVehicle).GetAIVehiclePtr().
                                                      GetNativeObject()
                                           : nullptr;
        native::IPursuit* targetPursuit = g_pGame->pPlatform->pMemory->IsReadable(targetAi)
                                              ? g_pGame->pAI->GetVehicleAI(targetAi).GetPursuit().GetNativeObject()
                                              : nullptr;
        const auto targetPursuitView = GetPursuit(targetPursuit);
        if (g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().inPursuit && targetPursuitView.IsValid()
            && targetPursuitView.GetTargetSimable()
                == ReadStatus().candidateTarget)
        {
            nativePursuit = targetPursuit;
            pursuitView = targetPursuitView;
            m_pursuit.SetRegistration(targetPursuit, playerVehicle);
            NFSLog(
                "PlayerCar registered with existing native racer pursuit " "without LocalPlayer offender link"
            );
        }
    }

    if (!pursuitView.IsValid())
    {
        // Clear the failed registration before rollback. A synchronous
        // AddVehicle below can restore a new valid registration this frame.
        m_pursuit.SetRegistration(nullptr, nullptr);
        if (ReadStatus().IsActive())
        {
            m_pursuit.GetTargetSelector().CancelSwitch();
            m_pursuit.m_session.Finish();
            g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().EndPursuit();
            m_pursuit.GetPendingVehicle().CompareExchange(nullptr, playerVehicle);
            if (m_pursuit.GetPlayerTarget())
            {
                g_pGame->pAI->GetTarget(m_pursuit.GetPlayerTarget()).Clear();
            }
            NFSLog("native police-player pursuit ended");
        }
        else if (ReadStatus().IsJoining() && now - ReadStatus().joinStartedAt > kMembershipDiagnosticIntervalMs)
        {
            auto& selector = m_pursuit.GetTargetSelector();
            native::ISimable* previousTarget = selector.IsInProgress() ? selector.GetPreviousTarget() : nullptr;
            FailJoin();
            selector.CancelSwitch();
            g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().StartPatrol();
            m_pursuit.GetPendingVehicle().CompareExchange(nullptr, playerVehicle);
            if (m_pursuit.GetPlayerTarget())
            {
                g_pGame->pAI->GetTarget(m_pursuit.GetPlayerTarget()).Clear();
            }
            m_pursuit.GetJoinFailureUntil() = now + kPursuitJoinFailureHudMs;
            if (previousTarget)
            {
                m_targeting.RestorePreviousPursuitTarget(
                    playerVehicle,
                    g_pGame->pPlayer->GetSimable().GetNativeObject(),
                    previousTarget,
                    g_pGame->pRace->IsPoliceArrestRaceActive()
                );
            }
            NFSLog(
                previousTarget
                    ? "target join timed out; previous police pursuit restoration dispatched"
                    : "native police-player pursuit join timed out"
            );
        }
        return;
    }

    if (!g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().inPursuit)
    {
        // EndPursuit is the native participant-side lifetime signal. Do not
        // keep a stale task merely because its memory still has a valid
        // AIPursuit vtable.
        if (m_pursuit.GetPlayerTarget())
        {
            g_pGame->pAI->GetTarget(m_pursuit.GetPlayerTarget()).Clear();
        }
        g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().targetVehicle = {};
        m_pursuit.m_session.Finish();
        m_pursuit.GetTargetSelector().CancelSwitch();
        m_pursuit.SetRegistration(nullptr, nullptr);
        return;
    }

    native::ISimable* target = pursuitView.GetTargetSimable();
    void* expected = ReadStatus().IsJoining() ? ReadStatus().candidateTarget : ReadStatus().activeTarget;
    if (!target || (expected && target != expected))
    {
        const auto status = pursuitView.GetPursuitStatus();
        const bool completed = cpa::nfs::IsCompletedPursuit(status, pursuitView.IsPerpBusted());

        if (completed && ReadStatus().IsActive())
        {
            // Clearing/recycling the offender target is part of native
            // Busted/Evaded teardown. Keep the participant attached until
            // AIPursuit calls IPursuitAI::EndPursuit; the branch above then
            // releases only the plugin-side references.
            return;
        }

        // Fail closed. A malformed request must never turn PlayerCar into
        // the offender or leave it attached to another racer's pursuit.
        pursuitView.RemoveVehicle(playerVehicle);
        g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().StartPatrol();
        if (m_pursuit.GetPlayerTarget())
        {
            g_pGame->pAI->GetTarget(m_pursuit.GetPlayerTarget()).Clear();
        }
        m_pursuit.SetRegistration(nullptr, nullptr);
        FailJoin();
        m_pursuit.GetTargetSelector().CancelSwitch();
        m_pursuit.GetJoinFailureUntil() = now + kPursuitJoinFailureHudMs;
        NFSLogWarning("rejected police-player pursuit with mismatched offender");
        return;
    }

    auto* currentTarget = m_targeting.FindMutableTarget(target);
    if (!currentTarget || !m_targeting.IsCurrentWorldTarget(*currentTarget))
    {
        pursuitView.RemoveVehicle(playerVehicle);
        g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().StartPatrol();
        if (m_pursuit.GetPlayerTarget())
        {
            g_pGame->pAI->GetTarget(m_pursuit.GetPlayerTarget()).Clear();
        }
        m_pursuit.GetPendingVehicle().CompareExchange(nullptr, playerVehicle);
        FailJoin();
        m_pursuit.SetRegistration(nullptr, nullptr);
        m_pursuit.GetJoinFailureUntil() = now + kPursuitJoinFailureHudMs;
        NFSLogWarning("rejected pursuit activation for stale world target");
        return;
    }

    const bool firstActivation = !ReadStatus().OwnsPursuit(nativePursuit);
    if (!m_pursuit.m_session.Activate(nativePursuit, target, currentTarget->worldGeneration))
    {
        return;
    }
    m_pursuit.GetJoinFailureUntil() = 0;
    m_pursuit.SetRegistration(nativePursuit, playerVehicle);
    m_targeting.m_targets.GetFocusTarget() = target;
    g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().pursuitTarget = pursuitView.GetTarget().GetNativeObject();
    g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().targetVehicle = currentTarget->vehicle;
    const bool cooldown = pursuitView.IsInCooldown();
    m_pursuit.m_session.SetCooldown(cooldown);
    const bool targetSwitchCompleted = m_pursuit.GetTargetSelector().CompleteIfMatches(target);
    if (firstActivation)
    {
        if (!targetSwitchCompleted)
        {
            PolicePursuitIntro::Start(currentTarget->vehicle.GetNativeVehicle());
        }
        NFSLog("PlayerCar joined native AI-racer pursuit as police");
    }
    if (targetSwitchCompleted)
    {
        g_pGame->pUI->pHUD->ClearTargetStatus();
        NFSLog("police-player pursuit target switch completed");
    }
}

void* CPursuitSystem::OnFindInterface(void* interfaceList, void* handle)
{
    if (interfaceList && interfaceList == g_pGame->pPlayer->GetPolicePlayer().GetAIObject() && g_pGame->pPlayer->
        GetPolicePlayer().GetPursuitAI().comObject == interfaceList)
    {
        if (handle == g_pGame->pPlayer->GetPolicePlayer().GetInterfaces().m_pAttachable && g_pGame->pPlayer->GetPolicePlayer()
            .GetAttachable().comObject == interfaceList)
        {
            void* nativeAttachable = g_pGame->pPlatform->GetHooks().m_pFindInterface
                                         ? g_pGame->pPlatform->GetHooks().m_pFindInterface(interfaceList, handle)
                                         : nullptr;
            if (nativeAttachable)
            {
                if (!g_pGame->pPlayer->GetPolicePlayer().GetDiagnostics().m_bNativeAttachablePreserved)
                {
                    NFSLog(
                        "native PlayerCar IAttachable preserved; " "sidecar fallback not required"
                    );
                    g_pGame->pPlayer->GetPolicePlayer().GetDiagnostics().m_bNativeAttachablePreserved = true;
                }
                return nativeAttachable;
            }
            if (!g_pGame->pPlayer->GetPolicePlayer().GetDiagnostics().m_bAttachableExposed)
            {
                NFSLogWarning("PlayerCar native IAttachable unavailable; " "sidecar adapter exposed");
                g_pGame->pPlayer->GetPolicePlayer().GetDiagnostics().m_bAttachableExposed = true;
            }
            return &g_pGame->pPlayer->GetPolicePlayer().GetAttachable();
        }
        if (handle == g_pGame->pPlayer->GetPolicePlayer().GetInterfaces().m_pPursuitAI)
        {
            if (!g_pGame->pPlayer->GetPolicePlayer().GetDiagnostics().m_bPursuitAIExposed)
            {
                NFSLog("native game requested player IPursuitAI; " "adapter exposed");
                g_pGame->pPlayer->GetPolicePlayer().GetDiagnostics().m_bPursuitAIExposed = true;
            }
            return &g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI();
        }
        if (handle == g_pGame->pPlayer->GetPolicePlayer().GetInterfaces().m_pPerpetrator && g_pGame->pPlayer->GetLifecycle().
            HoldsPoliceRole())
        {
            if (!g_pGame->pPlayer->GetPolicePlayer().GetDiagnostics().m_bPerpetratorSuppressed)
            {
                NFSLog("player IPerpetrator suppressed in police mode");
                g_pGame->pPlayer->GetPolicePlayer().GetDiagnostics().m_bPerpetratorSuppressed = true;
            }
            return nullptr;
        }
    }
    return g_pGame->pPlatform->GetHooks().m_pFindInterface
               ? g_pGame->pPlatform->GetHooks().m_pFindInterface(interfaceList, handle)
               : nullptr;
}

void CPursuitSystem::AcceptNativePolicePlayerRegistration(
    native::IPursuit* pursuitTask,
    native::IVehicle* playerVehicle,
    bool nativeAddSucceeded
)
{
    if (!g_pGame->pPlatform->pMemory->IsReadable(playerVehicle, mw05::layout::ComObjectSize) || !g_pGame->pPlatform->
        pMemory->IsReadable(pursuitTask))
    {
        return;
    }

    const auto pursuitView = GetPursuit(pursuitTask);
    native::ISimable* taskTarget = pursuitView.GetTargetSimable();
    native::ISimable* expectedTarget = ReadStatus().IsJoining() ? ReadStatus().candidateTarget : nullptr;
    static constexpr std::size_t kResultLineCapacity = 256;
    char resultLine[kResultLineCapacity]{};
    wsprintfA(
        resultLine,
        "native pursuit AddVehicle result: task=%p vehicle=%p " "success=%ld expected=%p target=%p requestTarget=%p "
        "callback=%ld",
        pursuitTask,
        playerVehicle,
        nativeAddSucceeded ? 1 : 0,
        expectedTarget,
        taskTarget,
        g_pGame->pAI->GetTarget(m_pursuit.GetPlayerTarget()).GetSimable(),
        g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().inPursuit ? 1 : 0
    );
    NFSLog(resultLine);

    const bool targetMatches = expectedTarget && taskTarget == expectedTarget;
    const bool nativeCallbackCompleted = g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().inPursuit;
    if (!nativeAddSucceeded || !targetMatches || !nativeCallbackCompleted)
    {
        if (nativeAddSucceeded)
        {
            pursuitView.RemoveVehicle(playerVehicle);
        }
        ClearPlayerLocalOffenderPursuitLink(playerVehicle);
        m_pursuit.SetRegistration(nullptr, nullptr);
        g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().StartPatrol();
        m_pursuit.HasNativeJoinFailed() = true;
        NFSLog(
            !nativeAddSucceeded
                ? "native pursuit rejected PlayerCar AddVehicle"
                : !targetMatches
                ? "native pursuit rejected mismatched offender target"
                : "native pursuit did not call PlayerCar StartPursuit"
        );
        return;
    }

    // AddVehicle plus the StartPursuit callback are the authoritative
    // police-participant registration. Keep the task in the police-player
    // session; publishing it through AIVehicleHuman::mPursuit would make
    // LocalPlayer treat its own car as the offender and lock the controls.
    if (!ClearPlayerLocalOffenderPursuitLink(playerVehicle))
    {
        NFSLogError("failed to isolate police participant from LocalPlayer pursuit");
        pursuitView.RemoveVehicle(playerVehicle);
        g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().StartPatrol();
        m_pursuit.HasNativeJoinFailed() = true;
        return;
    }
    m_pursuit.SetRegistration(pursuitTask, playerVehicle);
    m_pursuit.HasNativeJoinFailed() = false;
    if (m_pursuit.GetLastRegisteredTask() != pursuitTask)
    {
        m_pursuit.GetLastRegisteredTask() = pursuitTask;
        static constexpr std::size_t kLineCapacity = 224;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "police player accepted through native pursuit add path: "
            "task=%p vehicle=%p target=%p",
            pursuitTask,
            playerVehicle,
            pursuitView.GetTargetSimable());
        NFSLog(line);
    }
}

void CPursuitSystem::OnRegisterPolicePlayerWithNewPursuitTask(
    native::IPursuit* pursuitTask,
    std::uint32_t nativeAddResult
)
{
    // This callback runs immediately after the original task+0x78 call in the
    // new-pursuit branch at 0x43EE8F. The native call is the registration;
    // this helper only synchronizes the player-side pursuit adapter.
    native::IVehicle* playerVehicle = m_pursuit.RequestInFlightVehicle();
    if (!g_pGame->pPlatform->pMemory->IsReadable(playerVehicle, mw05::layout::ComObjectSize))
    {
        return;
    }
    AcceptNativePolicePlayerRegistration(pursuitTask, playerVehicle, nativeAddResult != 0u);
}

void CPursuitSystem::SuspendRuntimeIfPlayerVehicleReplaced()
{
    // A world can be replaced between HUD ticks without either update observing
    // the loading state. The binding then still names the destroyed PlayerCar,
    // whose memory may stay readable or already belong to another object. Drop
    // the runtime flag so every hook takes its inactive path; the next HUD tick
    // releases the old binding and prepares the current PlayerCar.
    auto& policePlayer = g_pGame->pPlayer->GetPolicePlayer();
    if (!ArePoliceRuntimeHooksActive() || !policePlayer.IsBound())
    {
        return;
    }
    // Build the identity as the HUD tick does, or IsSame could report a false
    // replacement: CreateFromSimable also rejects a differing ISimable pointer.
    const CVehicle current(g_pGame->pPlayer->GetSimable().GetVehicle().GetNativeObject());
    if (policePlayer.IsBoundTo(current))
    {
        return;
    }
    InterlockedExchange(&m_pursuitState.m_bPoliceRuntimeActive, 0L);

    static constexpr std::size_t kLineCapacity = 128;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "police runtime suspended: PlayerCar replaced before AICopManager update: bound=%p current=%p",
        policePlayer.GetVehicle(),
        current.GetNativeVehicle()
    );
    NFSLog(line);
}

void CPursuitSystem::OnCopManagerUpdate(native::AICopManager* manager)
{
    g_pGame->RefreshWorld();
    SuspendRuntimeIfPlayerVehicleReplaced();
    // Remember the offender before native busted cleanup clears cop targets.
    m_targeting.ObserveRaceCopAssignments();
    const auto copManager = g_pGame->pAI->GetCopManager(manager);
    if (!ArePoliceRuntimeHooksActive())
    {
        m_roadblocks.Cancel();
        // Cancel the transient broker before the stock manager sees it.
        // Re-presenting an outgoing PlayerCar while GRaceStatus is loading
        // keeps the old AIPursuit activity alive and blocks world teardown.
        CancelOutgoingPolicePlayerPursuitRequest(manager);
        m_backup.BeginManagerObservation();
        g_pGame->pSound->GetRadio().Clear();
        g_pGame->pSound->GetBullhorn().Clear();
        g_pGame->pPlatform->GetHooks().m_pCopManagerUpdate(manager);
        // This inactive update has no completion phase. Recheck the context
        // and prime observation only, matching the transition path's policy.
        m_backup.BeginManagerObservation();
        // HUD::Update stops before the pre-race world boundary is fully
        // observable. AICopManager still completes this update, making
        // this the last safe point at which to detach the outgoing
        // PlayerCar from SoundAI and its pursuit.
        g_pGame->RefreshWorld();
        CompletePoliceWorldTransitionCleanup();
        return;
    }
    InterlockedExchange(&m_pursuitState.m_bTransitionCleanupComplete, 0L);
    m_backup.BeginManagerObservation();
    native::IVehicle* pending = m_pursuit.GetPendingVehicle().Load();
    const bool requestFieldReadable = copManager.IsValid();
    native::IVehicle* request = copManager.GetPursuitRequestVehicle();

    // HUD/controller updates and AICopManager run at different points of the
    // frame. The game's transient request slot may be reset between them.
    // Present our accepted request again immediately before the exact native
    // consumer executes. Never overwrite a request owned by another AI cop.
    if (pending && requestFieldReadable)
    {
        if (!request)
        {
            if (copManager.SetPursuitRequestVehicle(pending))
            {
                request = pending;
            }
            if (!m_pursuit.GetDiagnostics().m_bBrokerRearmed)
            {
                NFSLog(
                    "late pursuit broker rearmed PlayerCar request " "for native AICopManager update"
                );
                m_pursuit.GetDiagnostics().m_bBrokerRearmed = true;
            }
        }
        else if (request != pending && !m_pursuit.GetDiagnostics().m_bBrokerDeferred)
        {
            NFSLog(
                "late pursuit broker deferred PlayerCar request; " "native police unit owns request slot"
            );
            m_pursuit.GetDiagnostics().m_bBrokerDeferred = true;
        }
    }
    m_pursuit.RequestInFlightVehicle() = request && request == pending ? request : nullptr;
    if (g_pGame->pPlatform->pMemory->IsReadable(g_pGame->pPlayer->GetPolicePlayer().GetVehicle()))
    {
        g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().SetNativePursuitRetention(
            ShouldRetainPolicePlayerPursuitMembership(g_pGame->pPlayer->GetPolicePlayer().GetVehicle())
        );
    }
    else
    {
        g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().SetNativePursuitRetention(false);
    }
    m_roadblocks.BeginManagerUpdate();
    g_pGame->pPlatform->GetHooks().m_pCopManagerUpdate(manager);
    m_roadblocks.CompleteManagerUpdate();
    m_targeting.ObserveRaceCopAssignments();
    m_backup.CompleteManagerObservation(manager);

    if (m_pursuit.RequestInFlightVehicle())
    {
        m_pursuit.GetPendingVehicle().CompareExchange(nullptr, m_pursuit.RequestInFlightVehicle());
    }
    m_pursuit.RequestInFlightVehicle() = nullptr;
    if (g_pGame->pPlatform->pMemory->IsReadable(g_pGame->pPlayer->GetPolicePlayer().GetVehicle()))
    {
        const DWORD now = GetTickCount();
        ReconcilePolicePlayerPursuitMembership(g_pGame->pPlayer->GetPolicePlayer().GetVehicle());
        SynchronizePolicePlayerPursuit(g_pGame->pPlayer->GetPolicePlayer().GetVehicle(), now);
        m_targeting.UpdatePlayerPursuitObservation(now);
    }
    g_pGame->pSound->SynchronizePoliceRadioContext();
}

bool CPursuitSystem::PreparePlayerInterfaceHandles()
{
    auto& interfaces = g_pGame->pPlayer->GetPolicePlayer().GetInterfaces();
    interfaces = nfs::VehicleInterfaceHandles::Resolve();
    if (!interfaces.IsValid())
    {
        NFSLogWarning("police-player interface handle unavailable; " "player interface hook disabled");
        return false;
    }
    return true;
}

bool CPursuitSystem::ValidatePolicePlayerOwnership(native::IVehicle* playerVehicle)
{
    const bool aiOwned = IsVehicleInCopManagerPoliceRoster(
        g_pGame->pAI->GetCopManager().GetNativeObject(),
        playerVehicle
    );
    if (aiOwned)
    {
        if (!g_pGame->pPlayer->GetPolicePlayer().GetDiagnostics().m_bUnsafeAiRosterOwnershipLogged)
        {
            NFSLog(
                "ERROR: PlayerCar entered AICopManager AI-owned " "roster; police runtime suspended"
            );
            g_pGame->pPlayer->GetPolicePlayer().GetDiagnostics().m_bUnsafeAiRosterOwnershipLogged = true;
        }
        return false;
    }
    g_pGame->pPlayer->GetPolicePlayer().GetDiagnostics().m_bUnsafeAiRosterOwnershipLogged = false;

    if (!ClearPlayerLocalOffenderPursuitLink(playerVehicle))
    {
        if (!g_pGame->pPlayer->GetPolicePlayer().GetDiagnostics().m_bOffenderPursuitIsolationFailureLogged)
        {
            NFSLogError(
                "ERROR: PlayerCar offender pursuit link could " "not be isolated; police runtime suspended"
            );
            g_pGame->pPlayer->GetPolicePlayer().GetDiagnostics().m_bOffenderPursuitIsolationFailureLogged = true;
        }
        return false;
    }
    g_pGame->pPlayer->GetPolicePlayer().GetDiagnostics().m_bOffenderPursuitIsolationFailureLogged = false;
    return true;
}

void CPursuitSystem::ReleasePolicePlayerRequestState()
{
    // A COP* PlayerCar can be replaced without leaving police-player mode
    // (restart, car switch, world reload). Remove the old car from its native
    // pursuit, but never send PlayerCar through AICopManager::OnDetached:
    // it was intentionally never attached to the AI-owned roster.
    if (m_pursuit.GetNativePursuit() || m_pursuit.GetRegisteredVehicle())
    {
        DetachPlayerFromPursuit();
    }
    g_pGame->pPlayer->GetPolicePlayer().UnbindWorldObjects();
    m_pursuit.GetRequestTarget().Reset();
    m_pursuit.GetPlayerTarget() = nullptr;
    g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().pursuitTarget = nullptr;
    m_pursuit.SetRegistration(nullptr, nullptr);
    ResetParticipation();
    m_backup.ResetPoliceBackupObservation();
    m_pursuit.HasNativeJoinFailed() = false;
    m_pursuit.GetJoinFailureUntil() = 0;
}

bool CPursuitSystem::ShouldRetainPolicePlayerPursuitMembership(native::IVehicle* playerVehicle)
{
    const auto session = ReadStatus();
    native::IPursuit* pursuit = session.activePursuit;
    const auto pursuitView = GetPursuit(pursuit);
    if (!ArePoliceRuntimeHooksActive() || !session.OwnsPursuit(pursuit) || m_pursuit.GetNativePursuit() != pursuit
        || m_pursuit.GetRegisteredVehicle() != playerVehicle || !g_pGame->pPlatform->pMemory->IsReadable(playerVehicle)
        || !pursuitView.IsValid() || pursuitView.IsPerpBusted()
        || cpa::nfs::IsTerminalPursuitStatus(pursuitView.GetPursuitStatus()))
    {
        return false;
    }

    native::ISimable* target = pursuitView.GetTargetSimable();
    if (!target || target != session.activeTarget)
    {
        return false;
    }
    auto* currentTarget = m_targeting.FindMutableTarget(target);
    return currentTarget && currentTarget->worldGeneration == session.activeWorldGeneration && m_targeting.
           IsCurrentWorldTarget(*currentTarget);
}

void CPursuitSystem::ReconcilePolicePlayerPursuitMembership(native::IVehicle* playerVehicle)
{
    auto& pursuitAi = g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI();
    const bool shouldRetain = ShouldRetainPolicePlayerPursuitMembership(playerVehicle);
    pursuitAi.SetNativePursuitRetention(shouldRetain);
    if (!pursuitAi.IsNativePursuitEndDeferred())
    {
        return;
    }

    if (!shouldRetain)
    {
        // The task became terminal while the manager was updating. Apply
        // the deferred participant callback now so normal teardown can
        // release the completed pursuit on this same frame.
        pursuitAi.EndPursuit();
        NFSLog("accepted deferred native IPursuitAI end for completed police-player pursuit");
        return;
    }

    native::IPursuit* pursuit = ReadStatus().activePursuit;
    const bool restored = GetPursuit(pursuit).AddVehicle(playerVehicle);
    if (!restored)
    {
        // A failed add can mean the native list already contains the car.
        // Keep the deferred marker and retry after the next manager tick;
        // importantly, do not destroy the valid plugin-side session.
        return;
    }

    pursuitAi.ClearDeferredNativePursuitEnd();
    ClearPlayerLocalOffenderPursuitLink(playerVehicle);
    m_pursuit.SetRegistration(pursuit, playerVehicle);
    NFSLog("PlayerCar native pursuit membership restored after reinforcement update");
}
} // namespace cpa::runtime
