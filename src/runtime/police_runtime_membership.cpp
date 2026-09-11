#include "runtime/police_runtime.hpp"

#include <cstddef>
#include "runtime/runtime_constants.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace cpa::runtime {

using namespace cpa::hooks;

bool PoliceRuntime::ClearPlayerLocalOffenderPursuitLink(
        void* playerVehicle) {
    void* playerAi = IVehicleView(playerVehicle).GetAIVehiclePtr().GetNativeObject();
    if (!IsReadable(
            playerAi,
            game::layout::VehicleAiPursuit +
                sizeof(void*))) {
        return false;
    }

    // AIVehicleHuman::mPursuit is part of the local-player perpetrator path.
    // LocalPlayer interprets any task published here as a pursuit *against*
    // PlayerCar and applies the stock busted input lock. Police membership is
    // represented independently by AIPursuit::AddVehicle and the sidecar
    // IPursuitAI, so a police PlayerCar must keep this offender-only link null.
    auto& offenderPursuit = game::Field<void*>(
        playerAi,
        game::layout::VehicleAiPursuit);
    if (offenderPursuit) {
        offenderPursuit = nullptr;
        DebugWrite(
            "cleared LocalPlayer offender pursuit link; "
            "native police membership retained");
    }
    return IVehicleAIView(playerAi).GetPursuit().GetNativeObject() == nullptr;
}

bool PoliceRuntime::ValidatePolicePlayerOwnership(
        void* playerVehicle) {
    const bool aiOwned =
        IsVehicleInCopManagerPoliceRoster(
            CopManager(),
            playerVehicle);
    if (aiOwned) {
        if (!m_player.GetDiagnostics().
                m_bUnsafeAiRosterOwnershipLogged) {
            DebugWrite(
                "ERROR: PlayerCar entered AICopManager AI-owned "
                "roster; police runtime suspended");
            m_player.GetDiagnostics().
                m_bUnsafeAiRosterOwnershipLogged = true;
        }
        return false;
    }
    m_player.GetDiagnostics().
        m_bUnsafeAiRosterOwnershipLogged = false;

    if (!ClearPlayerLocalOffenderPursuitLink(
            playerVehicle)) {
        if (!m_player.GetDiagnostics().
                m_bOffenderPursuitIsolationFailureLogged) {
            DebugWrite(
                "ERROR: PlayerCar offender pursuit link could "
                "not be isolated; police runtime suspended");
            m_player.GetDiagnostics().
                m_bOffenderPursuitIsolationFailureLogged = true;
        }
        return false;
    }
    m_player.GetDiagnostics().
        m_bOffenderPursuitIsolationFailureLogged = false;
    return true;
}

bool PoliceRuntime::PreparePolicePlayerRequest(
        void* playerVehicle, void* playerSimable) {
    void* manager = CopManager();
    if (!manager || !IsReadable(playerVehicle) ||
        !IsReadable(playerSimable)) {
        return false;
    }
    if (IsVehicleInCopManagerPoliceRoster(
            manager, playerVehicle)) {
        DebugWrite(
            "unsafe PlayerCar AI-roster ownership detected; "
            "police pursuit request rejected");
        return false;
    }
    const bool firstPreparation =
        !m_player.IsBound();
    if (m_player.IsBound() &&
        !m_player.IsBoundTo(
            playerSimable, playerVehicle)) {
        ReleasePolicePlayerRequestState();
    }

    // Never call AICopManager::OnAttached for PlayerCar. Although that is
    // the native path for AICopCar, it also inserts the local IVehicle into
    // mIVehicleList. The manager then runs AI ownership/activation methods
    // on it during Update, hiding the rendered car and disabling player
    // control. The pursuit-request branch consumes mPursuitRequestVehicle
    // directly and does not require roster membership.
    if (!m_pursuit.GetRequestTarget().BindOwner(
            playerSimable)) {
        DebugWrite(
            "failed to construct dedicated native police pursuit target");
        return false;
    }
    m_player.Bind(
        playerSimable, playerVehicle,
        m_player.GetAIObject());
    m_pursuit.PlayerTarget() =
        m_pursuit.GetRequestTarget().Get();
    m_player.GetPursuitAI().pursuitTarget =
        m_pursuit.PlayerTarget();
    if (firstPreparation) {
        DebugWrite(
            "PlayerCar prepared with dedicated native pursuit target "
            "outside AICopManager AI-owned roster");
    }
    return true;
}

void PoliceRuntime::ReleasePolicePlayerRequestState() {
    // A COP* PlayerCar can be replaced without leaving police-player mode
    // (restart, car switch, world reload). Remove the old car from its native
    // pursuit, but never send PlayerCar through AICopManager::OnDetached:
    // it was intentionally never attached to the AI-owned roster.
    if (m_pursuit.NativePursuit() ||
        m_pursuit.RegisteredVehicle()) {
        DetachPlayerFromPursuit();
    }
    m_player.UnbindWorldObjects();
    m_pursuit.GetRequestTarget().Reset();
    m_pursuit.PlayerTarget() = nullptr;
    m_player.GetPursuitAI().pursuitTarget = nullptr;
    m_pursuit.NativePursuit() = nullptr;
    m_pursuit.RegisteredVehicle() = nullptr;
    m_pursuit.GetSession().Reset();
    ResetPoliceBackupObservation();
    m_pursuit.NativeJoinFailed() = false;
    m_pursuit.JoinFailureUntil() = 0;
}

bool PoliceRuntime::ShouldRetainPolicePlayerPursuitMembership(
        void* playerVehicle) {
    auto& session = m_pursuit.GetSession();
    void* pursuit = session.activePursuit;
    if (!PoliceRuntimeHooksActive() ||
        !session.OwnsPursuit(pursuit) ||
        m_pursuit.NativePursuit() != pursuit ||
        m_pursuit.RegisteredVehicle() != playerVehicle ||
        !IsReadable(playerVehicle) ||
        !IPursuitView(pursuit).IsValid() ||
        IPursuitView(pursuit).IsPerpBusted() ||
        cpa::nfs::IsTerminalPursuitStatus(
            IPursuitView(pursuit).GetPursuitStatus())) {
        return false;
    }

    void* target = nfs::AITargetView(IPursuitView(pursuit).GetTarget().GetNativeObject()).GetSimable();
    if (!target || target != session.activeTarget) {
        return false;
    }
    auto* currentTarget = FindPursuitTarget(target);
    return currentTarget &&
        currentTarget->worldGeneration ==
            session.activeWorldGeneration &&
        IsCurrentWorldTarget(*currentTarget);
}

void PoliceRuntime::ReconcilePolicePlayerPursuitMembership(
        void* playerVehicle) {
    auto& pursuitAi = m_player.GetPursuitAI();
    const bool shouldRetain =
        ShouldRetainPolicePlayerPursuitMembership(
            playerVehicle);
    pursuitAi.SetNativePursuitRetention(shouldRetain);
    if (!pursuitAi.NativePursuitEndDeferred()) {
        return;
    }

    if (!shouldRetain) {
        // The task became terminal while the manager was updating. Apply
        // the deferred participant callback now so normal teardown can
        // release the completed pursuit on this same frame.
        pursuitAi.EndPursuit();
        DebugWrite(
            "accepted deferred native IPursuitAI end for completed police-player pursuit");
        return;
    }

    void* pursuit = m_pursuit.GetSession().activePursuit;
    const bool restored =
        IPursuitView(pursuit).AddVehicle(
            playerVehicle);
    if (!restored) {
        // A failed add can mean the native list already contains the car.
        // Keep the deferred marker and retry after the next manager tick;
        // importantly, do not destroy the valid plugin-side session.
        return;
    }

    pursuitAi.ClearDeferredNativePursuitEnd();
    ClearPlayerLocalOffenderPursuitLink(playerVehicle);
    m_pursuit.NativePursuit() = pursuit;
    m_pursuit.RegisteredVehicle() = playerVehicle;
    DebugWrite(
        "PlayerCar native pursuit membership restored after reinforcement update");
}

void PoliceRuntime::SynchronizePolicePlayerPursuit(
        void* playerVehicle, DWORD now) {
    if (!ClearPlayerLocalOffenderPursuitLink(
            playerVehicle)) {
        DebugWrite(
            "failed to isolate LocalPlayer from offender pursuit state");
        return;
    }
    void* nativePursuit =
        m_pursuit.RegisteredVehicle() == playerVehicle &&
        IPursuitView(m_pursuit.NativePursuit()).IsValid()
            ? m_pursuit.NativePursuit()
            : nullptr;

    // The native participant callback may already have ended membership.
    // Publish the arrest before the branch below drops its last reference.
    if (nativePursuit &&
        (IPursuitView(nativePursuit).IsPerpBusted() ||
         IPursuitView(nativePursuit).GetPursuitStatus() == PursuitStatus::Busted)) {
        SynchronizePoliceRadioContext();
    }

    if (m_pursuit.NativeJoinFailed() &&
        m_pursuit.GetSession().IsJoining()) {
        auto& selector =
            m_pursuit.GetTargetSelector();
        void* previousTarget =
            selector.IsInProgress()
                ? selector.GetPreviousTarget()
                : nullptr;
        if (m_pursuit.PlayerTarget()) {
            Clear(m_pursuit.PlayerTarget());
        }
        m_player.GetPursuitAI().StartPatrol();
        m_pursuit.NativePursuit() = nullptr;
        m_pursuit.RegisteredVehicle() = nullptr;
        m_pursuit.GetSession().FailJoin();
        m_pursuit.JoinFailureUntil() =
            now + kPursuitJoinFailureHudMs;
        m_pursuit.NativeJoinFailed() = false;
        selector.CancelSwitch();
        if (previousTarget) {
            RestorePreviousPursuitTarget(
                playerVehicle, PlayerSimable(),
                previousTarget,
                PoliceArrestRaceActive());
        }
        DebugWrite(
            previousTarget
                ? "native target join failed; previous police pursuit restoration dispatched"
                : "native police-player pursuit join failed");
        return;
    }

    // Joining an existing racer pursuit does not pass through the new-task
    // callsite. Resolve it from the selected offender after the manager's
    // stock update. Store it in the police-player session, never in
    // AIVehicleHuman::mPursuit (that field drives LocalPlayer's busted path).
    if (!IPursuitView(nativePursuit).IsValid() &&
        m_pursuit.GetSession().IsJoining()) {
        void* targetVehicle = IVehicleView::Find(ISimableView(m_pursuit.GetSession().candidateTarget)).GetNativeObject();
        void* targetAi =
            IsReadable(targetVehicle)
                ? IVehicleView(targetVehicle).GetAIVehiclePtr().GetNativeObject()
                : nullptr;
        void* targetPursuit =
            IsReadable(targetAi)
                ? IVehicleAIView(targetAi).GetPursuit().GetNativeObject()
                : nullptr;
        if (m_player.GetPursuitAI().inPursuit &&
            IPursuitView(targetPursuit).IsValid() &&
            nfs::AITargetView(IPursuitView(targetPursuit).GetTarget().GetNativeObject()).GetSimable() ==
                m_pursuit.GetSession().candidateTarget) {
            nativePursuit = targetPursuit;
            m_pursuit.NativePursuit() = targetPursuit;
            m_pursuit.RegisteredVehicle() = playerVehicle;
            DebugWrite(
                "PlayerCar registered with existing native racer pursuit "
                "without LocalPlayer offender link");
        }
    }

    if (!IPursuitView(nativePursuit).IsValid()) {
        if (m_pursuit.GetSession().IsActive()) {
            m_pursuit.GetTargetSelector().CancelSwitch();
            m_pursuit.GetSession().Finish();
            m_player.GetPursuitAI().EndPursuit();
            InterlockedCompareExchangePointer(
                &m_pursuit.PendingVehicle(),
                nullptr, playerVehicle);
            if (m_pursuit.PlayerTarget()) {
                Clear(m_pursuit.PlayerTarget());
            }
            DebugWrite(
                "native police-player pursuit ended");
        } else if (
            m_pursuit.GetSession().IsJoining() &&
            static_cast<DWORD>(
                now -
                m_pursuit.GetSession().joinStartedAt) >
                kMembershipDiagnosticIntervalMs) {
            auto& selector =
                m_pursuit.GetTargetSelector();
            void* previousTarget =
                selector.IsInProgress()
                    ? selector.GetPreviousTarget()
                    : nullptr;
            m_pursuit.GetSession().FailJoin();
            selector.CancelSwitch();
            m_player.GetPursuitAI().StartPatrol();
            InterlockedCompareExchangePointer(
                &m_pursuit.PendingVehicle(),
                nullptr, playerVehicle);
            if (m_pursuit.PlayerTarget()) {
                Clear(m_pursuit.PlayerTarget());
            }
            m_pursuit.JoinFailureUntil() =
                now + kPursuitJoinFailureHudMs;
            if (previousTarget) {
                RestorePreviousPursuitTarget(
                    playerVehicle, PlayerSimable(),
                    previousTarget,
                    PoliceArrestRaceActive());
            }
            DebugWrite(
                previousTarget
                    ? "target join timed out; previous police pursuit restoration dispatched"
                    : "native police-player pursuit join timed out");
        }
        m_pursuit.NativePursuit() = nullptr;
        m_pursuit.RegisteredVehicle() = nullptr;
        return;
    }

    if (!m_player.GetPursuitAI().inPursuit) {
        // EndPursuit is the native participant-side lifetime signal. Do not
        // keep a stale task merely because its memory still has a valid
        // AIPursuit vtable.
        if (m_pursuit.PlayerTarget()) {
            Clear(m_pursuit.PlayerTarget());
        }
        m_player.GetPursuitAI().targetSimable = nullptr;
        m_player.GetPursuitAI().targetVehicle = nullptr;
        m_pursuit.GetSession().Finish();
        m_pursuit.GetTargetSelector().CancelSwitch();
        m_pursuit.NativePursuit() = nullptr;
        m_pursuit.RegisteredVehicle() = nullptr;
        return;
    }

    void* target =
        nfs::AITargetView(IPursuitView(nativePursuit).GetTarget().GetNativeObject()).GetSimable();
    void* expected =
        m_pursuit.GetSession().IsJoining()
            ? m_pursuit.GetSession().candidateTarget
            : m_pursuit.GetSession().activeTarget;
    if (!target || (expected && target != expected)) {
        const auto status =
            IPursuitView(nativePursuit).GetPursuitStatus();
        const bool completed =
            cpa::nfs::IsCompletedPursuit(
                status,
                IPursuitView(nativePursuit).IsPerpBusted());

        if (completed &&
            m_pursuit.GetSession().IsActive()) {
            // Clearing/recycling the offender target is part of native
            // Busted/Evaded teardown. Keep the participant attached until
            // AIPursuit calls IPursuitAI::EndPursuit; the branch above then
            // releases only the plugin-side references.
            return;
        }

        // Fail closed. A malformed request must never turn PlayerCar into
        // the offender or leave it attached to another racer's pursuit.
        IPursuitView(nativePursuit).RemoveVehicle(playerVehicle);
        m_player.GetPursuitAI().StartPatrol();
        if (m_pursuit.PlayerTarget()) {
            Clear(m_pursuit.PlayerTarget());
        }
        m_pursuit.NativePursuit() = nullptr;
        m_pursuit.RegisteredVehicle() = nullptr;
        m_pursuit.GetSession().FailJoin();
        m_pursuit.GetTargetSelector().CancelSwitch();
        m_pursuit.JoinFailureUntil() =
            now + kPursuitJoinFailureHudMs;
        DebugWrite(
            "rejected police-player pursuit with mismatched offender");
        return;
    }

    auto* currentTarget = FindPursuitTarget(target);
    if (!currentTarget ||
        !IsCurrentWorldTarget(*currentTarget)) {
        IPursuitView(nativePursuit).RemoveVehicle(playerVehicle);
        m_player.GetPursuitAI().StartPatrol();
        if (m_pursuit.PlayerTarget()) {
            Clear(m_pursuit.PlayerTarget());
        }
        InterlockedCompareExchangePointer(
            &m_pursuit.PendingVehicle(),
            nullptr, playerVehicle);
        m_pursuit.GetSession().FailJoin();
        m_pursuit.NativePursuit() = nullptr;
        m_pursuit.RegisteredVehicle() = nullptr;
        m_pursuit.JoinFailureUntil() =
            now + kPursuitJoinFailureHudMs;
        DebugWrite(
            "rejected pursuit activation for stale world target");
        return;
    }

    const bool firstActivation =
        !m_pursuit.GetSession().OwnsPursuit(nativePursuit);
    if (!m_pursuit.GetSession().Activate(
            nativePursuit, target,
            currentTarget->worldGeneration)) {
        return;
    }
    m_pursuit.JoinFailureUntil() = 0;
    m_pursuit.NativePursuit() = nativePursuit;
    m_pursuit.RegisteredVehicle() = playerVehicle;
    m_pursuit.FocusTarget() = target;
    m_player.GetPursuitAI().pursuitTarget =
        IPursuitView(nativePursuit).GetTarget().GetNativeObject();
    m_player.GetPursuitAI().targetSimable = target;
    const bool cooldown =
        IPursuitView(nativePursuit).IsInCooldown();
    m_pursuit.GetSession().SetCooldown(cooldown);
    const bool targetSwitchCompleted =
        m_pursuit.GetTargetSelector().
            CompleteIfMatches(target);
    if (firstActivation) {
        DebugWrite(
            "PlayerCar joined native AI-racer pursuit as police");
    }
    if (targetSwitchCompleted) {
        m_hud.GetState().m_szStatusText[0] = '\0';
        DebugWrite(
            "police-player pursuit target switch completed");
    }
}

void* PoliceRuntime::OnFindInterface(
        void* interfaceList, void* handle) {
    if (interfaceList &&
        interfaceList == m_player.GetAIObject() &&
        m_player.GetPursuitAI().comObject ==
            interfaceList) {
        if (handle == m_player.GetInterfaces().m_pAttachable &&
            m_player.GetAttachable().comObject ==
                interfaceList) {
            void* nativeAttachable =
                m_hooks.m_pFindInterface
                    ? m_hooks.m_pFindInterface(
                          interfaceList, handle)
                    : nullptr;
            if (nativeAttachable) {
                if (!m_player.GetDiagnostics().
                        m_bNativeAttachablePreserved) {
                    DebugWrite(
                        "native PlayerCar IAttachable preserved; "
                        "sidecar fallback not required");
                    m_player.GetDiagnostics().
                        m_bNativeAttachablePreserved = true;
                }
                return nativeAttachable;
            }
            if (!m_player.GetDiagnostics().m_bAttachableExposed) {
                DebugWrite(
                    "PlayerCar native IAttachable unavailable; "
                    "sidecar adapter exposed");
                m_player.GetDiagnostics().m_bAttachableExposed = true;
            }
            return &m_player.GetAttachable();
        }
        if (handle == m_player.GetInterfaces().m_pPursuitAI) {
            if (!m_player.GetDiagnostics().m_bPursuitAIExposed) {
                DebugWrite(
                    "native game requested player IPursuitAI; "
                    "adapter exposed");
                m_player.GetDiagnostics().m_bPursuitAIExposed = true;
            }
            return &m_player.GetPursuitAI();
        }
        if (handle == m_player.GetInterfaces().m_pPerpetrator &&
            m_lifecycle.HoldsPoliceRole()) {
            if (!m_player.GetDiagnostics().m_bPerpetratorSuppressed) {
                DebugWrite(
                    "player IPerpetrator suppressed in police mode");
                m_player.GetDiagnostics().m_bPerpetratorSuppressed = true;
            }
            return nullptr;
        }
    }
    return m_hooks.m_pFindInterface
        ? m_hooks.m_pFindInterface(interfaceList, handle)
        : nullptr;
}

void PoliceRuntime::AcceptNativePolicePlayerRegistration(
        void* pursuitTask, void* playerVehicle,
        bool nativeAddSucceeded) {
    if (!IsReadable(playerVehicle, game::layout::ComObjectSize) ||
        !IsReadable(pursuitTask)) {
        return;
    }

    void* taskTarget =
        nfs::AITargetView(IPursuitView(pursuitTask).GetTarget().GetNativeObject()).GetSimable();
    void* expectedTarget =
        m_pursuit.GetSession().IsJoining()
            ? m_pursuit.GetSession().candidateTarget
            : nullptr;
    static constexpr std::size_t kResultLineCapacity = 256;
    char resultLine[kResultLineCapacity]{};
    wsprintfA(
        resultLine,
        "native pursuit AddVehicle result: task=%p vehicle=%p "
        "success=%ld expected=%p target=%p requestTarget=%p "
        "callback=%ld",
        pursuitTask, playerVehicle,
        nativeAddSucceeded ? 1 : 0,
        expectedTarget, taskTarget,
        nfs::AITargetView(m_pursuit.PlayerTarget()).GetSimable(),
        m_player.GetPursuitAI().inPursuit ? 1 : 0);
    DebugWrite(resultLine);

    const bool targetMatches =
        expectedTarget &&
        taskTarget == expectedTarget;
    const bool nativeCallbackCompleted =
        m_player.GetPursuitAI().inPursuit;
    if (!nativeAddSucceeded ||
        !targetMatches ||
        !nativeCallbackCompleted) {
        if (nativeAddSucceeded) {
            IPursuitView(pursuitTask).RemoveVehicle(playerVehicle);
        }
        ClearPlayerLocalOffenderPursuitLink(playerVehicle);
        m_pursuit.NativePursuit() = nullptr;
        m_pursuit.RegisteredVehicle() = nullptr;
        m_player.GetPursuitAI().StartPatrol();
        m_pursuit.NativeJoinFailed() = true;
        DebugWrite(
            !nativeAddSucceeded
                ? "native pursuit rejected PlayerCar AddVehicle"
                : !targetMatches
                    ? "native pursuit rejected mismatched offender target"
                    : "native pursuit did not call PlayerCar StartPursuit");
        return;
    }

    // AddVehicle plus the StartPursuit callback are the authoritative
    // police-participant registration. Keep the task in the police-player
    // session; publishing it through AIVehicleHuman::mPursuit would make
    // LocalPlayer treat its own car as the offender and lock the controls.
    if (!ClearPlayerLocalOffenderPursuitLink(
            playerVehicle)) {
        DebugWrite(
            "failed to isolate police participant from LocalPlayer pursuit");
        IPursuitView(pursuitTask).RemoveVehicle(playerVehicle);
        m_player.GetPursuitAI().StartPatrol();
        m_pursuit.NativeJoinFailed() = true;
        return;
    }
    m_pursuit.NativePursuit() = pursuitTask;
    m_pursuit.RegisteredVehicle() = playerVehicle;
    m_pursuit.NativeJoinFailed() = false;
    if (m_pursuit.LastRegisteredTask() != pursuitTask) {
        m_pursuit.LastRegisteredTask() = pursuitTask;
        static constexpr std::size_t kLineCapacity = 224;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "police player accepted through native pursuit add path: "
            "task=%p vehicle=%p target=%p",
            pursuitTask, playerVehicle,
            nfs::AITargetView(IPursuitView(pursuitTask).GetTarget().GetNativeObject()).GetSimable());
        DebugWrite(line);
    }
}

void PoliceRuntime::OnRegisterPolicePlayerWithNewPursuitTask(
        void* pursuitTask, std::uint32_t nativeAddResult) {
    // This callback runs immediately after the original task+0x78 call in the
    // new-pursuit branch at 0x43EE8F. The native call is the registration;
    // this helper only synchronizes the player-side pursuit adapter.
    void* playerVehicle =
        m_pursuit.RequestInFlightVehicle();
    if (!IsReadable(playerVehicle, game::layout::ComObjectSize)) {
        return;
    }
    AcceptNativePolicePlayerRegistration(
        pursuitTask, playerVehicle,
        nativeAddResult != 0u);
}

void PoliceRuntime::OnCopManagerUpdate(void* manager) {
    const CAICopManager copManager(manager);
    if (!PoliceRuntimeHooksActive()) {
        // Cancel the transient broker before the stock manager sees it.
        // Re-presenting an outgoing PlayerCar while GRaceStatus is loading
        // keeps the old AIPursuit activity alive and blocks world teardown.
        CancelOutgoingPolicePlayerPursuitRequest(
            manager);
        SynchronizePoliceBackup(manager);
        m_pursuit.GetRadio().Clear();
        m_pursuit.GetBullhorn().Clear();
        m_hooks.m_pCopManagerUpdate(manager);
        SynchronizePoliceBackup(manager);
        // HUD::Update stops before the pre-race world boundary is fully
        // observable. AICopManager still completes this update, making
        // this the last safe point at which to detach the outgoing
        // PlayerCar from SoundAI and its pursuit.
        CompletePoliceWorldTransitionCleanup();
        return;
    }
    InterlockedExchange(
        &m_world.m_bTransitionCleanupComplete, 0L);
    SynchronizePoliceBackup(manager);
    void* pending = InterlockedCompareExchangePointer(
        &m_pursuit.PendingVehicle(),
        nullptr, nullptr);
    const bool requestFieldReadable =
        copManager.IsValid();
    void* request =
        copManager.GetPursuitRequestVehicle();

    // HUD/controller updates and AICopManager run at different points of the
    // frame. The game's transient request slot may be reset between them.
    // Present our accepted request again immediately before the exact native
    // consumer executes. Never overwrite a request owned by another AI cop.
    if (pending && requestFieldReadable) {
        if (!request) {
            if (copManager.SetPursuitRequestVehicle(
                    pending)) {
                request = pending;
            }
            if (!m_pursuit.GetDiagnostics().m_bBrokerRearmed) {
                DebugWrite(
                    "late pursuit broker rearmed PlayerCar request "
                    "for native AICopManager update");
                m_pursuit.GetDiagnostics().m_bBrokerRearmed = true;
            }
        } else if (
            request != pending &&
            !m_pursuit.GetDiagnostics().m_bBrokerDeferred) {
            DebugWrite(
                "late pursuit broker deferred PlayerCar request; "
                "native police unit owns request slot");
            m_pursuit.GetDiagnostics().m_bBrokerDeferred = true;
        }
    }
    m_pursuit.RequestInFlightVehicle() =
        request && request == pending
            ? request
            : nullptr;
    if (IsReadable(m_player.GetVehicle())) {
        m_player.GetPursuitAI().SetNativePursuitRetention(
            ShouldRetainPolicePlayerPursuitMembership(
                m_player.GetVehicle()));
    } else {
        m_player.GetPursuitAI().SetNativePursuitRetention(false);
    }
    m_hooks.m_pCopManagerUpdate(manager);
    SynchronizePoliceBackup(manager, true);

    if (m_pursuit.RequestInFlightVehicle()) {
        InterlockedCompareExchangePointer(
            &m_pursuit.PendingVehicle(),
            nullptr,
            m_pursuit.RequestInFlightVehicle());
    }
    m_pursuit.RequestInFlightVehicle() = nullptr;
    if (IsReadable(m_player.GetVehicle())) {
        const DWORD now = GetTickCount();
        ReconcilePolicePlayerPursuitMembership(
            m_player.GetVehicle());
        SynchronizePolicePlayerPursuit(
            m_player.GetVehicle(),
            now);
        UpdatePlayerPursuitObservation(
            m_player.GetVehicle(),
            now);
    }
    SynchronizePoliceRadioContext();
}

bool PoliceRuntime::PreparePlayerInterfaceHandles() {
    const auto getHandle =
        reinterpret_cast<GetInterfaceHandleFn>(
            Rebase(
                game::address::function::
                    GetPursuitAiInterfaceHandle));
    m_player.GetInterfaces().m_pPursuitAI =
        getHandle ? getHandle() : nullptr;
    const auto getAttachableHandle =
        reinterpret_cast<GetInterfaceHandleFn>(
            Rebase(
                game::address::function::
                    GetAttachableInterfaceHandle));
    m_player.GetInterfaces().m_pAttachable =
        getAttachableHandle
            ? getAttachableHandle()
            : nullptr;
    const auto getPerpetratorHandle =
        reinterpret_cast<GetInterfaceHandleFn>(
            Rebase(
                game::address::function::
                    GetPerpetratorInterfaceHandle));
    m_player.GetInterfaces().m_pPerpetrator =
        getPerpetratorHandle
            ? getPerpetratorHandle()
            : nullptr;
    if (!m_player.GetInterfaces().m_pPursuitAI ||
        !m_player.GetInterfaces().m_pAttachable ||
        !m_player.GetInterfaces().m_pPerpetrator) {
        DebugWrite(
            "police-player interface handle unavailable; "
            "player interface hook disabled");
        return false;
    }
    return true;
}

}  // namespace cpa::runtime
