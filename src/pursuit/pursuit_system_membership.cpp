#include "pursuit/pursuit_system.hpp"
#include "game/game.hpp"
#include "nfs/mw05/types.hpp"

#include "audio/sound_system.hpp"
#include "pursuit/backup/backup_component.hpp"
#include "career/career_system.hpp"
#include "core/game_memory.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/constants/hud_constants.hpp"
#include "hud/hud_system.hpp"
#include "nfs/cop_manager.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/constants/pursuit_constants.hpp"
#include "pursuit/targeting_component.hpp"
#include "race/race_system.hpp"
#include "runtime/types/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace cpa::runtime
{
using nfs::CAICopManager;
using nfs::IPursuitView;
using nfs::ISimableView;
using nfs::IVehicleAIView;
using nfs::IVehicleView;
using nfs::PursuitStatus;

using namespace cpa::hooks;

bool CPursuitSystem::ClearPlayerLocalOffenderPursuitLink(native::IVehicle* playerVehicle)
{
    native::IVehicleAI* playerAi = g_pGame->pVehicles->GetVehicle(playerVehicle).GetAIVehiclePtr().GetNativeObject();
    if (!g_pGame->pPlatform->pMemory->IsReadable(playerAi, game::layout::VehicleAiPursuit + sizeof(void*)))
    {
        return false;
    }

    // AIVehicleHuman::mPursuit is part of the local-player perpetrator path.
    // LocalPlayer interprets any task published here as a pursuit *against*
    // PlayerCar and applies the stock busted input lock. Police membership is
    // represented independently by AIPursuit::AddVehicle and the sidecar
    // IPursuitAI, so a police PlayerCar must keep this offender-only link null.
    auto& offenderPursuit = game::Field<void*>(playerAi, game::layout::VehicleAiPursuit);
    if (offenderPursuit)
    {
        offenderPursuit = nullptr;
        g_pGame->pPlatform->LogMessage(
            "cleared LocalPlayer offender pursuit link; " "native police membership retained"
        );
    }
    return g_pGame->pAI->GetVehicleAI(playerAi).GetPursuit().GetNativeObject() == nullptr;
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
        g_pGame->pPlatform->LogMessage(
            "unsafe PlayerCar AI-roster ownership detected; " "police pursuit request rejected"
        );
        return false;
    }
    const bool firstPreparation = !g_pGame->pPlayer->PolicePlayer().IsBound();
    if (g_pGame->pPlayer->PolicePlayer().IsBound() && !g_pGame->pPlayer->PolicePlayer().IsBoundTo(
            g_pGame->pVehicles->GetSimable(playerSimable).GetNativeObject(),
            g_pGame->pVehicles->GetVehicle(playerVehicle).GetNativeObject()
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
        g_pGame->pPlatform->LogMessage("failed to construct dedicated native police pursuit target");
        return false;
    }
    g_pGame->pPlayer->PolicePlayer().Bind(
        g_pGame->pVehicles->GetSimable(playerSimable).GetNativeObject(),
        g_pGame->pVehicles->GetVehicle(playerVehicle).GetNativeObject(),
        g_pGame->pPlayer->PolicePlayer().GetAIObject()
    );
    m_pursuit.PlayerTarget() = m_pursuit.GetRequestTarget().GetNativeObject();
    g_pGame->pPlayer->PolicePlayer().GetPursuitAI().pursuitTarget = m_pursuit.PlayerTarget();
    if (firstPreparation)
    {
        g_pGame->pPlatform->LogMessage(
            "PlayerCar prepared with dedicated native pursuit target " "outside AICopManager AI-owned roster"
        );
    }
    return true;
}

void CPursuitSystem::SynchronizePolicePlayerPursuit(native::IVehicle* playerVehicle, DWORD now)
{
    if (!ClearPlayerLocalOffenderPursuitLink(playerVehicle))
    {
        g_pGame->pPlatform->LogMessage("failed to isolate LocalPlayer from offender pursuit state");
        return;
    }
    native::IPursuit* nativePursuit = m_pursuit.RegisteredVehicle() == playerVehicle && g_pGame->pAI->GetPursuit(
                                          m_pursuit.NativePursuit()
                                      ).IsValid()
                                          ? m_pursuit.NativePursuit()
                                          : nullptr;

    // The native participant callback may already have ended membership.
    // Publish the arrest before the branch below drops its last reference.
    if (nativePursuit && (g_pGame->pAI->GetPursuit(nativePursuit).IsPerpBusted() || g_pGame->pAI->GetPursuit(
                              nativePursuit
                          ).GetPursuitStatus() == PursuitStatus::Busted))
    {
        g_pGame->pSound->SynchronizePoliceRadioContext();
    }

    if (m_pursuit.NativeJoinFailed() && g_pGame->pPlayer->Session().IsJoining())
    {
        auto& selector = m_pursuit.GetTargetSelector();
        native::ISimable* previousTarget = selector.IsInProgress() ? selector.GetPreviousTarget() : nullptr;
        if (m_pursuit.PlayerTarget())
        {
            g_pGame->pAI->GetTarget(m_pursuit.PlayerTarget()).Clear();
        }
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().StartPatrol();
        m_pursuit.NativePursuit() = nullptr;
        m_pursuit.RegisteredVehicle() = nullptr;
        g_pGame->pPlayer->Session().FailJoin();
        m_pursuit.JoinFailureUntil() = now + kPursuitJoinFailureHudMs;
        m_pursuit.NativeJoinFailed() = false;
        selector.CancelSwitch();
        if (previousTarget)
        {
            m_targeting.RestorePreviousPursuitTarget(
                playerVehicle,
                g_pGame->pPlayer->GetSimable().GetNativeObject(),
                previousTarget,
                g_pGame->pRace->PoliceArrestRaceActive()
            );
        }
        g_pGame->pPlatform->LogMessage(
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
    if (!g_pGame->pAI->GetPursuit(nativePursuit).IsValid() && g_pGame->pPlayer->Session().IsJoining())
    {
        native::IVehicle* targetVehicle = g_pGame->pVehicles->FindVehicle(
            g_pGame->pVehicles->GetSimable(g_pGame->pPlayer->Session().candidateTarget)
        ).GetNativeObject();
        native::IVehicleAI* targetAi = g_pGame->pPlatform->pMemory->IsReadable(targetVehicle)
                                           ? g_pGame->pVehicles->GetVehicle(targetVehicle).GetAIVehiclePtr().
                                                      GetNativeObject()
                                           : nullptr;
        native::IPursuit* targetPursuit = g_pGame->pPlatform->pMemory->IsReadable(targetAi)
                                              ? g_pGame->pAI->GetVehicleAI(targetAi).GetPursuit().GetNativeObject()
                                              : nullptr;
        if (g_pGame->pPlayer->PolicePlayer().GetPursuitAI().inPursuit && g_pGame->pAI->GetPursuit(targetPursuit).
            IsValid() && g_pGame->pAI->GetTarget(g_pGame->pAI->GetPursuit(targetPursuit).GetTarget().GetNativeObject()).
                                  GetSimable() == g_pGame->pPlayer->Session().candidateTarget)
        {
            nativePursuit = targetPursuit;
            m_pursuit.NativePursuit() = targetPursuit;
            m_pursuit.RegisteredVehicle() = playerVehicle;
            g_pGame->pPlatform->LogMessage(
                "PlayerCar registered with existing native racer pursuit " "without LocalPlayer offender link"
            );
        }
    }

    if (!g_pGame->pAI->GetPursuit(nativePursuit).IsValid())
    {
        if (g_pGame->pPlayer->Session().IsActive())
        {
            m_pursuit.GetTargetSelector().CancelSwitch();
            g_pGame->pPlayer->Session().Finish();
            g_pGame->pPlayer->PolicePlayer().GetPursuitAI().EndPursuit();
            m_pursuit.PendingVehicle().CompareExchange(nullptr, playerVehicle);
            if (m_pursuit.PlayerTarget())
            {
                g_pGame->pAI->GetTarget(m_pursuit.PlayerTarget()).Clear();
            }
            g_pGame->pPlatform->LogMessage("native police-player pursuit ended");
        }
        else if (g_pGame->pPlayer->Session().IsJoining() && now - g_pGame->pPlayer->Session().joinStartedAt >
                 kMembershipDiagnosticIntervalMs)
        {
            auto& selector = m_pursuit.GetTargetSelector();
            native::ISimable* previousTarget = selector.IsInProgress() ? selector.GetPreviousTarget() : nullptr;
            g_pGame->pPlayer->Session().FailJoin();
            selector.CancelSwitch();
            g_pGame->pPlayer->PolicePlayer().GetPursuitAI().StartPatrol();
            m_pursuit.PendingVehicle().CompareExchange(nullptr, playerVehicle);
            if (m_pursuit.PlayerTarget())
            {
                g_pGame->pAI->GetTarget(m_pursuit.PlayerTarget()).Clear();
            }
            m_pursuit.JoinFailureUntil() = now + kPursuitJoinFailureHudMs;
            if (previousTarget)
            {
                m_targeting.RestorePreviousPursuitTarget(
                    playerVehicle,
                    g_pGame->pPlayer->GetSimable().GetNativeObject(),
                    previousTarget,
                    g_pGame->pRace->PoliceArrestRaceActive()
                );
            }
            g_pGame->pPlatform->LogMessage(
                previousTarget
                    ? "target join timed out; previous police pursuit restoration dispatched"
                    : "native police-player pursuit join timed out"
            );
        }
        m_pursuit.NativePursuit() = nullptr;
        m_pursuit.RegisteredVehicle() = nullptr;
        return;
    }

    if (!g_pGame->pPlayer->PolicePlayer().GetPursuitAI().inPursuit)
    {
        // EndPursuit is the native participant-side lifetime signal. Do not
        // keep a stale task merely because its memory still has a valid
        // AIPursuit vtable.
        if (m_pursuit.PlayerTarget())
        {
            g_pGame->pAI->GetTarget(m_pursuit.PlayerTarget()).Clear();
        }
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().targetSimable = nullptr;
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().targetVehicle = nullptr;
        g_pGame->pPlayer->Session().Finish();
        m_pursuit.GetTargetSelector().CancelSwitch();
        m_pursuit.NativePursuit() = nullptr;
        m_pursuit.RegisteredVehicle() = nullptr;
        return;
    }

    native::ISimable* target = g_pGame->pAI->GetTarget(
        g_pGame->pAI->GetPursuit(nativePursuit).GetTarget().GetNativeObject()
    ).GetSimable();
    void* expected = g_pGame->pPlayer->Session().IsJoining()
                         ? g_pGame->pPlayer->Session().candidateTarget
                         : g_pGame->pPlayer->Session().activeTarget;
    if (!target || (expected && target != expected))
    {
        const auto status = g_pGame->pAI->GetPursuit(nativePursuit).GetPursuitStatus();
        const bool completed = cpa::nfs::IsCompletedPursuit(
            status,
            g_pGame->pAI->GetPursuit(nativePursuit).IsPerpBusted()
        );

        if (completed && g_pGame->pPlayer->Session().IsActive())
        {
            // Clearing/recycling the offender target is part of native
            // Busted/Evaded teardown. Keep the participant attached until
            // AIPursuit calls IPursuitAI::EndPursuit; the branch above then
            // releases only the plugin-side references.
            return;
        }

        // Fail closed. A malformed request must never turn PlayerCar into
        // the offender or leave it attached to another racer's pursuit.
        g_pGame->pAI->GetPursuit(nativePursuit).RemoveVehicle(playerVehicle);
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().StartPatrol();
        if (m_pursuit.PlayerTarget())
        {
            g_pGame->pAI->GetTarget(m_pursuit.PlayerTarget()).Clear();
        }
        m_pursuit.NativePursuit() = nullptr;
        m_pursuit.RegisteredVehicle() = nullptr;
        g_pGame->pPlayer->Session().FailJoin();
        m_pursuit.GetTargetSelector().CancelSwitch();
        m_pursuit.JoinFailureUntil() = now + kPursuitJoinFailureHudMs;
        g_pGame->pPlatform->LogMessage("rejected police-player pursuit with mismatched offender");
        return;
    }

    auto* currentTarget = m_targeting.FindPursuitTarget(target);
    if (!currentTarget || !m_targeting.IsCurrentWorldTarget(*currentTarget))
    {
        g_pGame->pAI->GetPursuit(nativePursuit).RemoveVehicle(playerVehicle);
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().StartPatrol();
        if (m_pursuit.PlayerTarget())
        {
            g_pGame->pAI->GetTarget(m_pursuit.PlayerTarget()).Clear();
        }
        m_pursuit.PendingVehicle().CompareExchange(nullptr, playerVehicle);
        g_pGame->pPlayer->Session().FailJoin();
        m_pursuit.NativePursuit() = nullptr;
        m_pursuit.RegisteredVehicle() = nullptr;
        m_pursuit.JoinFailureUntil() = now + kPursuitJoinFailureHudMs;
        g_pGame->pPlatform->LogMessage("rejected pursuit activation for stale world target");
        return;
    }

    const bool firstActivation = !g_pGame->pPlayer->Session().OwnsPursuit(nativePursuit);
    if (!g_pGame->pPlayer->Session().Activate(nativePursuit, target, currentTarget->worldGeneration))
    {
        return;
    }
    m_pursuit.JoinFailureUntil() = 0;
    m_pursuit.NativePursuit() = nativePursuit;
    m_pursuit.RegisteredVehicle() = playerVehicle;
    m_pursuit.FocusTarget() = target;
    g_pGame->pPlayer->PolicePlayer().GetPursuitAI().pursuitTarget = g_pGame->pAI->GetPursuit(nativePursuit).GetTarget().
                                                                             GetNativeObject();
    g_pGame->pPlayer->PolicePlayer().GetPursuitAI().targetSimable = target;
    const bool cooldown = g_pGame->pAI->GetPursuit(nativePursuit).IsInCooldown();
    g_pGame->pPlayer->Session().SetCooldown(cooldown);
    const bool targetSwitchCompleted = m_pursuit.GetTargetSelector().CompleteIfMatches(target);
    if (firstActivation)
    {
        g_pGame->pPlatform->LogMessage("PlayerCar joined native AI-racer pursuit as police");
    }
    if (targetSwitchCompleted)
    {
        g_pGame->pHUD->Hud().GetState().m_szStatusText[0] = '\0';
        g_pGame->pPlatform->LogMessage("police-player pursuit target switch completed");
    }
}

void* CPursuitSystem::OnFindInterface(void* interfaceList, void* handle)
{
    if (interfaceList && interfaceList == g_pGame->pPlayer->PolicePlayer().GetAIObject() && g_pGame->pPlayer->
        PolicePlayer().GetPursuitAI().comObject == interfaceList)
    {
        if (handle == g_pGame->pPlayer->PolicePlayer().GetInterfaces().m_pAttachable && g_pGame->pPlayer->PolicePlayer()
            .GetAttachable().comObject == interfaceList)
        {
            void* nativeAttachable = g_pGame->pPlatform->Hooks().m_pFindInterface
                                         ? g_pGame->pPlatform->Hooks().m_pFindInterface(interfaceList, handle)
                                         : nullptr;
            if (nativeAttachable)
            {
                if (!g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bNativeAttachablePreserved)
                {
                    g_pGame->pPlatform->LogMessage(
                        "native PlayerCar IAttachable preserved; " "sidecar fallback not required"
                    );
                    g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bNativeAttachablePreserved = true;
                }
                return nativeAttachable;
            }
            if (!g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bAttachableExposed)
            {
                g_pGame->pPlatform->LogMessage("PlayerCar native IAttachable unavailable; " "sidecar adapter exposed");
                g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bAttachableExposed = true;
            }
            return &g_pGame->pPlayer->PolicePlayer().GetAttachable();
        }
        if (handle == g_pGame->pPlayer->PolicePlayer().GetInterfaces().m_pPursuitAI)
        {
            if (!g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bPursuitAIExposed)
            {
                g_pGame->pPlatform->LogMessage("native game requested player IPursuitAI; " "adapter exposed");
                g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bPursuitAIExposed = true;
            }
            return &g_pGame->pPlayer->PolicePlayer().GetPursuitAI();
        }
        if (handle == g_pGame->pPlayer->PolicePlayer().GetInterfaces().m_pPerpetrator && g_pGame->pPlayer->Lifecycle().
            HoldsPoliceRole())
        {
            if (!g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bPerpetratorSuppressed)
            {
                g_pGame->pPlatform->LogMessage("player IPerpetrator suppressed in police mode");
                g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bPerpetratorSuppressed = true;
            }
            return nullptr;
        }
    }
    return g_pGame->pPlatform->Hooks().m_pFindInterface
               ? g_pGame->pPlatform->Hooks().m_pFindInterface(interfaceList, handle)
               : nullptr;
}

void CPursuitSystem::AcceptNativePolicePlayerRegistration(
    native::IPursuit* pursuitTask,
    native::IVehicle* playerVehicle,
    bool nativeAddSucceeded
)
{
    if (!g_pGame->pPlatform->pMemory->IsReadable(playerVehicle, game::layout::ComObjectSize) || !g_pGame->pPlatform->
        pMemory->IsReadable(pursuitTask))
    {
        return;
    }

    native::ISimable* taskTarget = g_pGame->pAI->GetTarget(
        g_pGame->pAI->GetPursuit(pursuitTask).GetTarget().GetNativeObject()
    ).GetSimable();
    native::ISimable* expectedTarget = g_pGame->pPlayer->Session().IsJoining()
                                           ? g_pGame->pPlayer->Session().candidateTarget
                                           : nullptr;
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
        g_pGame->pAI->GetTarget(m_pursuit.PlayerTarget()).GetSimable(),
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().inPursuit ? 1 : 0
    );
    g_pGame->pPlatform->LogMessage(resultLine);

    const bool targetMatches = expectedTarget && taskTarget == expectedTarget;
    const bool nativeCallbackCompleted = g_pGame->pPlayer->PolicePlayer().GetPursuitAI().inPursuit;
    if (!nativeAddSucceeded || !targetMatches || !nativeCallbackCompleted)
    {
        if (nativeAddSucceeded)
        {
            g_pGame->pAI->GetPursuit(pursuitTask).RemoveVehicle(playerVehicle);
        }
        ClearPlayerLocalOffenderPursuitLink(playerVehicle);
        m_pursuit.NativePursuit() = nullptr;
        m_pursuit.RegisteredVehicle() = nullptr;
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().StartPatrol();
        m_pursuit.NativeJoinFailed() = true;
        g_pGame->pPlatform->LogMessage(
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
        g_pGame->pPlatform->LogMessage("failed to isolate police participant from LocalPlayer pursuit");
        g_pGame->pAI->GetPursuit(pursuitTask).RemoveVehicle(playerVehicle);
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().StartPatrol();
        m_pursuit.NativeJoinFailed() = true;
        return;
    }
    m_pursuit.NativePursuit() = pursuitTask;
    m_pursuit.RegisteredVehicle() = playerVehicle;
    m_pursuit.NativeJoinFailed() = false;
    if (m_pursuit.LastRegisteredTask() != pursuitTask)
    {
        m_pursuit.LastRegisteredTask() = pursuitTask;
        static constexpr std::size_t kLineCapacity = 224;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "police player accepted through native pursuit add path: " "task=%p vehicle=%p target=%p",
            pursuitTask,
            playerVehicle,
            g_pGame->pAI->GetTarget(g_pGame->pAI->GetPursuit(pursuitTask).GetTarget().GetNativeObject()).GetSimable()
        );
        g_pGame->pPlatform->LogMessage(line);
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
    if (!g_pGame->pPlatform->pMemory->IsReadable(playerVehicle, game::layout::ComObjectSize))
    {
        return;
    }
    AcceptNativePolicePlayerRegistration(pursuitTask, playerVehicle, nativeAddResult != 0u);
}

void CPursuitSystem::OnCopManagerUpdate(native::AICopManager* manager)
{
    const auto copManager = g_pGame->pAI->GetCopManager(manager);
    if (!PoliceRuntimeHooksActive())
    {
        // Cancel the transient broker before the stock manager sees it.
        // Re-presenting an outgoing PlayerCar while GRaceStatus is loading
        // keeps the old AIPursuit activity alive and blocks world teardown.
        CancelOutgoingPolicePlayerPursuitRequest(manager);
        m_backup.SynchronizePoliceBackup(manager);
        g_pGame->pSound->Radio().Clear();
        g_pGame->pSound->Bullhorn().Clear();
        g_pGame->pPlatform->Hooks().m_pCopManagerUpdate(manager);
        m_backup.SynchronizePoliceBackup(manager);
        // HUD::Update stops before the pre-race world boundary is fully
        // observable. AICopManager still completes this update, making
        // this the last safe point at which to detach the outgoing
        // PlayerCar from SoundAI and its pursuit.
        CompletePoliceWorldTransitionCleanup();
        return;
    }
    InterlockedExchange(&m_pursuitState.m_bTransitionCleanupComplete, 0L);
    m_backup.SynchronizePoliceBackup(manager);
    native::IVehicle* pending = m_pursuit.PendingVehicle().Load();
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
                g_pGame->pPlatform->LogMessage(
                    "late pursuit broker rearmed PlayerCar request " "for native AICopManager update"
                );
                m_pursuit.GetDiagnostics().m_bBrokerRearmed = true;
            }
        }
        else if (request != pending && !m_pursuit.GetDiagnostics().m_bBrokerDeferred)
        {
            g_pGame->pPlatform->LogMessage(
                "late pursuit broker deferred PlayerCar request; " "native police unit owns request slot"
            );
            m_pursuit.GetDiagnostics().m_bBrokerDeferred = true;
        }
    }
    m_pursuit.RequestInFlightVehicle() = request && request == pending ? request : nullptr;
    if (g_pGame->pPlatform->pMemory->IsReadable(g_pGame->pPlayer->PolicePlayer().GetVehicle()))
    {
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().SetNativePursuitRetention(
            ShouldRetainPolicePlayerPursuitMembership(g_pGame->pPlayer->PolicePlayer().GetVehicle())
        );
    }
    else
    {
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().SetNativePursuitRetention(false);
    }
    g_pGame->pPlatform->Hooks().m_pCopManagerUpdate(manager);
    m_backup.SynchronizePoliceBackup(manager, true);

    if (m_pursuit.RequestInFlightVehicle())
    {
        m_pursuit.PendingVehicle().CompareExchange(nullptr, m_pursuit.RequestInFlightVehicle());
    }
    m_pursuit.RequestInFlightVehicle() = nullptr;
    if (g_pGame->pPlatform->pMemory->IsReadable(g_pGame->pPlayer->PolicePlayer().GetVehicle()))
    {
        const DWORD now = GetTickCount();
        ReconcilePolicePlayerPursuitMembership(g_pGame->pPlayer->PolicePlayer().GetVehicle());
        SynchronizePolicePlayerPursuit(g_pGame->pPlayer->PolicePlayer().GetVehicle(), now);
        m_targeting.UpdatePlayerPursuitObservation(g_pGame->pPlayer->PolicePlayer().GetVehicle(), now);
    }
    g_pGame->pSound->SynchronizePoliceRadioContext();
}

bool CPursuitSystem::PreparePlayerInterfaceHandles()
{
    const auto getHandle = reinterpret_cast<GetInterfaceHandleFn>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::GetPursuitAiInterfaceHandle
    ));
    g_pGame->pPlayer->PolicePlayer().GetInterfaces().m_pPursuitAI = getHandle ? getHandle() : nullptr;
    const auto getAttachableHandle = reinterpret_cast<GetInterfaceHandleFn>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::GetAttachableInterfaceHandle
    ));
    g_pGame->pPlayer->PolicePlayer().GetInterfaces().m_pAttachable = getAttachableHandle
                                                                         ? getAttachableHandle()
                                                                         : nullptr;
    const auto getPerpetratorHandle = reinterpret_cast<GetInterfaceHandleFn>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::GetPerpetratorInterfaceHandle
    ));
    g_pGame->pPlayer->PolicePlayer().GetInterfaces().m_pPerpetrator = getPerpetratorHandle
                                                                          ? getPerpetratorHandle()
                                                                          : nullptr;
    if (!g_pGame->pPlayer->PolicePlayer().GetInterfaces().m_pPursuitAI || !g_pGame->pPlayer->PolicePlayer().
        GetInterfaces().m_pAttachable || !g_pGame->pPlayer->PolicePlayer().GetInterfaces().m_pPerpetrator)
    {
        g_pGame->pPlatform->LogMessage("police-player interface handle unavailable; " "player interface hook disabled");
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
        if (!g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bUnsafeAiRosterOwnershipLogged)
        {
            g_pGame->pPlatform->LogMessage(
                "ERROR: PlayerCar entered AICopManager AI-owned " "roster; police runtime suspended"
            );
            g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bUnsafeAiRosterOwnershipLogged = true;
        }
        return false;
    }
    g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bUnsafeAiRosterOwnershipLogged = false;

    if (!ClearPlayerLocalOffenderPursuitLink(playerVehicle))
    {
        if (!g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bOffenderPursuitIsolationFailureLogged)
        {
            g_pGame->pPlatform->LogMessage(
                "ERROR: PlayerCar offender pursuit link could " "not be isolated; police runtime suspended"
            );
            g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bOffenderPursuitIsolationFailureLogged = true;
        }
        return false;
    }
    g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bOffenderPursuitIsolationFailureLogged = false;
    return true;
}

void CPursuitSystem::ReleasePolicePlayerRequestState()
{
    // A COP* PlayerCar can be replaced without leaving police-player mode
    // (restart, car switch, world reload). Remove the old car from its native
    // pursuit, but never send PlayerCar through AICopManager::OnDetached:
    // it was intentionally never attached to the AI-owned roster.
    if (m_pursuit.NativePursuit() || m_pursuit.RegisteredVehicle())
    {
        DetachPlayerFromPursuit();
    }
    g_pGame->pPlayer->PolicePlayer().UnbindWorldObjects();
    m_pursuit.GetRequestTarget().Reset();
    m_pursuit.PlayerTarget() = nullptr;
    g_pGame->pPlayer->PolicePlayer().GetPursuitAI().pursuitTarget = nullptr;
    m_pursuit.NativePursuit() = nullptr;
    m_pursuit.RegisteredVehicle() = nullptr;
    g_pGame->pPlayer->Session().Reset();
    m_backup.ResetPoliceBackupObservation();
    m_pursuit.NativeJoinFailed() = false;
    m_pursuit.JoinFailureUntil() = 0;
}

bool CPursuitSystem::ShouldRetainPolicePlayerPursuitMembership(native::IVehicle* playerVehicle)
{
    auto& session = g_pGame->pPlayer->Session();
    native::IPursuit* pursuit = session.activePursuit;
    if (!PoliceRuntimeHooksActive() || !session.OwnsPursuit(pursuit) || m_pursuit.NativePursuit() != pursuit ||
        m_pursuit.RegisteredVehicle() != playerVehicle || !g_pGame->pPlatform->pMemory->IsReadable(playerVehicle) || !
        g_pGame->pAI->GetPursuit(pursuit).IsValid() || g_pGame->pAI->GetPursuit(pursuit).IsPerpBusted() ||
        cpa::nfs::IsTerminalPursuitStatus(g_pGame->pAI->GetPursuit(pursuit).GetPursuitStatus()))
    {
        return false;
    }

    native::ISimable* target = g_pGame->pAI->GetPursuit(pursuit).GetTargetSimable();
    if (!target || target != session.activeTarget)
    {
        return false;
    }
    auto* currentTarget = m_targeting.FindPursuitTarget(target);
    return currentTarget && currentTarget->worldGeneration == session.activeWorldGeneration && m_targeting.
           IsCurrentWorldTarget(*currentTarget);
}

void CPursuitSystem::ReconcilePolicePlayerPursuitMembership(native::IVehicle* playerVehicle)
{
    auto& pursuitAi = g_pGame->pPlayer->PolicePlayer().GetPursuitAI();
    const bool shouldRetain = ShouldRetainPolicePlayerPursuitMembership(playerVehicle);
    pursuitAi.SetNativePursuitRetention(shouldRetain);
    if (!pursuitAi.NativePursuitEndDeferred())
    {
        return;
    }

    if (!shouldRetain)
    {
        // The task became terminal while the manager was updating. Apply
        // the deferred participant callback now so normal teardown can
        // release the completed pursuit on this same frame.
        pursuitAi.EndPursuit();
        g_pGame->pPlatform->LogMessage("accepted deferred native IPursuitAI end for completed police-player pursuit");
        return;
    }

    native::IPursuit* pursuit = g_pGame->pPlayer->Session().activePursuit;
    const bool restored = g_pGame->pAI->GetPursuit(pursuit).AddVehicle(playerVehicle);
    if (!restored)
    {
        // A failed add can mean the native list already contains the car.
        // Keep the deferred marker and retry after the next manager tick;
        // importantly, do not destroy the valid plugin-side session.
        return;
    }

    pursuitAi.ClearDeferredNativePursuitEnd();
    ClearPlayerLocalOffenderPursuitLink(playerVehicle);
    m_pursuit.NativePursuit() = pursuit;
    m_pursuit.RegisteredVehicle() = playerVehicle;
    g_pGame->pPlatform->LogMessage("PlayerCar native pursuit membership restored after reinforcement update");
}
} // namespace cpa::runtime
