#include "runtime/police_runtime.hpp"
#include "nfs/mw05/addresses.hpp"

#include <cstddef>
#include "runtime/runtime_constants.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace cpa::runtime {

using namespace cpa::hooks;

void PoliceRuntime::LogMessage(const char* message) {
    Instance().DebugWrite(message);
}

bool PoliceRuntime::EnsurePoliceCareerIconResource() {
    return Instance().m_lzcResourceLoaderInstalled &&
        Instance().m_lzcResourceLoader.
            EnsurePoliceCareerIconQueued();
}

void PoliceRuntime::OnPoliceCareerIconResourceReady() {
    Instance().m_policeCareerMenu.OnIconResourceReady();
}

void CPA_CDECL PoliceRuntime::HookSetSoundControlFlag(
        int enabled, int flagIndex, int source) {
    Instance().OnSetSoundControlFlag(enabled, flagIndex, source);
}

void CPA_THISCALL PoliceRuntime::HookHudTick(
        void* self, std::uint32_t argument1,
        std::uint32_t argument2) {
    Instance().OnHudTick(self, argument1, argument2);
}

void* CPA_FASTCALL PoliceRuntime::HookHudPackageLoad(
        void* manager, void*, const char* packageName,
        std::uint32_t category) {
    return Instance().OnHudPackageLoad(
        manager, packageName, category);
}

bool CPA_FASTCALL PoliceRuntime::HookFEPackageStartup(
        void* package, void*, void* gameInterface) {
    return Instance().OnFEPackageStartup(
        package, gameInterface);
}

void CPA_THISCALL PoliceRuntime::HookCarSelectRefresh(
        void* self) {
    Instance().OnCarSelectRefresh(self);
}

void CPA_FASTCALL PoliceRuntime::HookCarSelectNotify(
        void* self, void*, std::uint32_t message,
        void* object, std::uint32_t param1,
        std::uint32_t param2) {
    Instance().OnCarSelectNotify(
        self, message, object,
        param1, param2);
}

void* CPA_THISCALL PoliceRuntime::HookFindInterface(
        void* interfaceList, void* handle) {
    return Instance().OnFindInterface(interfaceList, handle);
}

void CPA_CDECL PoliceRuntime::RegisterPolicePlayerWithNewPursuitTask(
        void* pursuitTask, std::uint32_t nativeAddResult) {
    Instance().OnRegisterPolicePlayerWithNewPursuitTask(
        pursuitTask, nativeAddResult);
}

void CPA_THISCALL PoliceRuntime::HookCopManagerUpdate(void* manager) {
    Instance().OnCopManagerUpdate(manager);
}

int CPA_THISCALL PoliceRuntime::HookPursuitSupportRequest(
        void* pursuit) {
    return Instance().OnPursuitSupportRequest(pursuit);
}

void CPA_THISCALL PoliceRuntime::HookSoundAiSyncPursuit(void* soundAi) {
    Instance().OnSoundAiSyncPursuit(soundAi);
}

void CPA_THISCALL PoliceRuntime::HookSoundAiUpdateVoiceActors(void* soundAi) {
    Instance().OnSoundAiUpdateVoiceActors(soundAi);
}

void CPA_THISCALL PoliceRuntime::HookSoundAiUpdatePoliceVehicles(
        void* soundAi) {
    Instance().OnSoundAiUpdatePoliceVehicles(soundAi);
}

void CPA_THISCALL PoliceRuntime::HookMusicFlowSetControl(
        void* musicFlow, const void* message) {
    Instance().OnMusicFlowSetControl(
        musicFlow, message);
}

void CPA_THISCALL PoliceRuntime::HookMusicFlowStopInteractive(
        void* musicFlow) {
    Instance().OnMusicFlowStopInteractive(musicFlow);
}

void CPA_THISCALL PoliceRuntime::HookMusicFlowStartLicensed(
        void* musicFlow, std::uint32_t eventId) {
    Instance().OnMusicFlowStartLicensed(
        musicFlow, eventId);
}

void CPA_THISCALL PoliceRuntime::HookEaxCopLostVisual(void* eaxCop) {
    Instance().OnEaxCopLostVisual(eaxCop);
}

void CPA_THISCALL PoliceRuntime::HookMinimapTick(
        void* self, void* player) {
    Instance().OnMinimapTick(self, player);
}

void CPA_THISCALL PoliceRuntime::HookRacerBustedUpdateRanks(void* nativeStatus) {
    // Race -> freeroam can leave racers in GRaceStatus after its parameters
    // are cleared. Native 0x005FDEB5 dereferences those parameters unchecked.
    // This tail-jump hook runs AFTER native bust flags and timer updates;
    // returning still lets AIPursuit execute its native ForceStop call.
    if (!GRaceStatusView(nativeStatus).GetParameters()) {
        Instance().DebugWrite(
            "racer busted: skipped race rank update without race parameters");
        return;
    }
    using UpdateRanksFn = void(CPA_THISCALL*)(void*);
    reinterpret_cast<UpdateRanksFn>(
        cpa::GameMemory::Rebase(
            game::address::function::RaceStatusUpdateRanks))(nativeStatus);
}

bool CPA_THISCALL PoliceRuntime::HookBuildVehicleAudioSnapshot(
        game::ActiveVehicleAudioComponent* component,
        game::VehicleAudioSnapshot* snapshot) {
    return Instance().OnBuildVehicleAudioSnapshot(
        component, snapshot);
}

void CPA_THISCALL PoliceRuntime::HookInitializeCarSfxContainer(
        void* self, std::uint32_t componentMask) {
    Instance().OnInitializeCarSfxContainer(
        self, componentMask);
}

void CPA_THISCALL PoliceRuntime::HookCarSfxSirenBind(
        void* self, void* owner) {
    Instance().OnCarSfxSirenBind(self, owner);
}

void CPA_THISCALL PoliceRuntime::HookSetCopGoal(
        void* self, void* requestedTarget,
        void* requestedSimable) {
    Instance().OnSetCopGoal(
        self, requestedTarget, requestedSimable);
}

void CPA_CDECL PoliceRuntime::HookScriptSpawnCop(
        void* requestedElement, const char* vehicleName,
        bool inPursuit, bool roadBlock) {
    Instance().OnScriptSpawnCop(
        requestedElement, vehicleName,
        inPursuit, roadBlock);
}

bool PoliceRuntime::CameraBarrierFilterEnabled() {
    auto& self = Instance();
    return self.m_config.m_bIgnoreTrackBarriers &&
        self.m_barrierFilter.IsAppliedTo(ISimableView(self.PlayerSimable()));
}

void CPA_CDECL PoliceRuntime::HookKnockoutRacer(void* racerSimable) {
    Instance().OnKnockoutRacer(racerSimable);
}

int CPA_CDECL PoliceRuntime::HookNotifyRaceFinished(
        void* racerSimable) {
    return Instance().OnNotifyRaceFinished(
        racerSimable);
}

void CPA_THISCALL PoliceRuntime::HookRacerDriveTaskUpdate(void* task, float dt) {
    auto& self = Instance();
    // 0x418DF0 stores IVehicle at task+0x3C; 0x42EEAC stores
    // Simable::GetRigidBody() at task+0x48. No task pointers are retained.
    if (cpa::GameMemory::IsReadable(task, game::layout::RacerDriveTaskReadableSize)) {
        void* vehicle = game::Field<void*>(task, game::layout::RacerDriveTaskVehicle);
        for (int i = 0; i < self.m_pursuit.TargetCount(); ++i) {
            auto& target = self.m_pursuit.GetTargets()[i];
            if (target.vehicle != vehicle || !target.arrestedInFreeRoam ||
                !self.IsCurrentWorldTarget(target, false)) continue;

            // ForceStop's InstantStop consumer is InputPlayer, not this AI.
            // Apply the same native rigid-body operations explicitly and
            // omit the driving calculation that would accelerate the racer.
            void* body = game::Field<void*>(task, game::layout::RacerDriveTaskRigidBody);
            using SetVectorFn = void(CPA_THISCALL*)(void*, const Vector3*);
            const auto setAngular = cpa::GameMemory::VirtualFunction<SetVectorFn>(body, game::slot::RigidBodySetAngularVelocity);
            const auto setLinear = cpa::GameMemory::VirtualFunction<SetVectorFn>(body, game::slot::RigidBodySetLinearVelocity);
            if (setAngular && setLinear &&
                cpa::GameMemory::IsExecutableAddress(reinterpret_cast<void*>(setAngular)) &&
                cpa::GameMemory::IsExecutableAddress(reinterpret_cast<void*>(setLinear))) {
                const Vector3 zero{};
                // Matches native 0x68D014..0x68D03D, including call order.
                setAngular(body, &zero);
                setLinear(body, &zero);
                if (!target.arrestPhysicsApplied) {
                    static constexpr std::size_t kLineCapacity = 192;
                    char line[kLineCapacity]{};
                    wsprintfA(line,
                        "FREE ROAM arrest physics applied: vehicle=%p task=%p body=%p; driving task suppressed",
                        vehicle, task, body);
                    self.DebugWrite(line);
                    target.arrestPhysicsApplied = true;
                }
            }
            return;
        }
    }
    using UpdateFn = void(CPA_THISCALL*)(void*, float);
    reinterpret_cast<UpdateFn>(cpa::GameMemory::Rebase(
        game::address::function::RacerDriveTaskUpdate))(task, dt);
}

void CPA_THISCALL PoliceRuntime::HookVehicleForceStopOff(
        void* vehicle, std::uint32_t flags) {
    auto& self = Instance();
    for (int i = 0; i < self.m_pursuit.TargetCount(); ++i) {
        const auto& target = self.m_pursuit.GetTargets()[i];
        if (target.vehicle == vehicle && target.arrestedInFreeRoam &&
            self.IsCurrentWorldTarget(target, false)) {
            // Native AI cleanup may release the stop on every update.
            // Preserve arrest bits, but allow other stop owners to release theirs.
            flags &= ~game::vehicle_stop::ArrestedFreeRoam;
            break;
        }
    }
    self.m_hooks.m_pVehicleForceStopOff(vehicle, flags);
}

bool CPA_THISCALL PoliceRuntime::HookMinimapRacerIsActive(void* vehicle) {
    auto& self = Instance();
    if (!IVehicleView(vehicle).IsActive()) return false;
    for (int i = 0; i < self.m_pursuit.TargetCount(); ++i) {
        const auto& target = self.m_pursuit.GetTargets()[i];
        if (target.vehicle == vehicle && target.arrestedInFreeRoam &&
            target.worldGeneration == self.m_lifecycle.GetWorldGeneration()) {
            return false;
        }
    }
    if (!self.m_hud.GetState().m_bPoliceMinimapEnabled) return true;
    const bool visible = self.AnyPoliceHasDirectViewOf(vehicle);
    if (IVehicleView(vehicle).GetSimable().GetNativeObject() ==
            self.m_pursuit.GetSession().activeTarget) {
        static DWORD lastLogAt = 0;
        const DWORD now = GetTickCount();
        if (now - lastLogAt >= kMinimapDiagnosticIntervalMs) {
            lastLogAt = now;
            static constexpr std::size_t kLineCapacity = 160;
            char line[kLineCapacity]{};
            wsprintfA(line,
                "minimap target visibility: vehicle=%p directView=%d marker=%s",
                vehicle, visible ? 1 : 0, visible ? "shown" : "hidden");
            self.DebugWrite(line);
        }
    }
    return visible;
}

void CPA_THISCALL PoliceRuntime::HookMinimapUpdatePolice(void* minimap, void* vehicle) {
    auto& self = Instance();
    using UpdateFn = void(CPA_THISCALL*)(void*, void*);
    const auto update = reinterpret_cast<UpdateFn>(self.Rebase(game::address::function::UpdateMinimapPoliceVehicle));
    if (!self.m_hud.GetState().m_bPoliceMinimapEnabled) {
        update(minimap, vehicle);
        return;
    }
    // The native police-marker pass reads this byte at 579E48h,
    // 579EE5h and 579FE3h's preceding gate. It bypasses both the
    // player's pursuit/cooldown gate and individual cop detection gates.
    // Scope the override to this drawing call, never the whole HUD tick.
    auto& showAll = *reinterpret_cast<std::uint8_t*>(self.Rebase(game::address::global::MinimapShowAllPolice));
    const auto saved = showAll;
    showAll = 1;
    update(minimap, vehicle);
    showAll = saved;
}

hooks::GameHookCallbacks PoliceRuntime::CreateHookCallbacks() {
    hooks::GameHookCallbacks callbacks;
    callbacks.HookBuildVehicleAudioSnapshot = &HookBuildVehicleAudioSnapshot;
    callbacks.HookCarSelectNotify = &HookCarSelectNotify;
    callbacks.HookCarSelectRefresh = &HookCarSelectRefresh;
    callbacks.HookCarSfxSirenBind = &HookCarSfxSirenBind;
    callbacks.HookCopManagerUpdate = &HookCopManagerUpdate;
    callbacks.HookEaxCopLostVisual = &HookEaxCopLostVisual;
    callbacks.HookFEPackageStartup = &HookFEPackageStartup;
    callbacks.HookFindInterface = &HookFindInterface;
    callbacks.HookHudPackageLoad = &HookHudPackageLoad;
    callbacks.HookHudTick = &HookHudTick;
    callbacks.HookInitializeCarSfxContainer = &HookInitializeCarSfxContainer;
    callbacks.HookKnockoutRacer = &HookKnockoutRacer;
    callbacks.HookMinimapRacerIsActive = &HookMinimapRacerIsActive;
    callbacks.HookMinimapTick = &HookMinimapTick;
    callbacks.HookMinimapUpdatePolice = &HookMinimapUpdatePolice;
    callbacks.HookMusicFlowSetControl = &HookMusicFlowSetControl;
    callbacks.HookMusicFlowStartLicensed = &HookMusicFlowStartLicensed;
    callbacks.HookMusicFlowStopInteractive = &HookMusicFlowStopInteractive;
    callbacks.HookNotifyRaceFinished = &HookNotifyRaceFinished;
    callbacks.HookPursuitSupportRequest = &HookPursuitSupportRequest;
    callbacks.HookRacerBustedUpdateRanks = &HookRacerBustedUpdateRanks;
    callbacks.HookRacerDriveTaskUpdate = &HookRacerDriveTaskUpdate;
    callbacks.HookScriptSpawnCop = &HookScriptSpawnCop;
    callbacks.HookSetCopGoal = &HookSetCopGoal;
    callbacks.HookSetSoundControlFlag = &HookSetSoundControlFlag;
    callbacks.HookSoundAiSyncPursuit = &HookSoundAiSyncPursuit;
    callbacks.HookSoundAiUpdatePoliceVehicles = &HookSoundAiUpdatePoliceVehicles;
    callbacks.HookSoundAiUpdateVoiceActors = &HookSoundAiUpdateVoiceActors;
    callbacks.HookVehicleForceStopOff = &HookVehicleForceStopOff;
    callbacks.RegisterPolicePlayerWithNewPursuitTask = &RegisterPolicePlayerWithNewPursuitTask;
    callbacks.PrepareInterfaces = &PrepareInterfaces;
    callbacks.OnMusicStopOriginalReady = &OnMusicStopOriginalReady;
    return callbacks;
}

bool PoliceRuntime::PrepareInterfaces() {
    return Instance().PreparePlayerInterfaceHandles();
}

void PoliceRuntime::OnMusicStopOriginalReady() {
    auto& self = Instance();
    self.m_interactiveMusic.SetStopInteractiveOriginal(self.m_hooks.m_pMusicFlowStopInteractive);
}

}  // namespace cpa::runtime
