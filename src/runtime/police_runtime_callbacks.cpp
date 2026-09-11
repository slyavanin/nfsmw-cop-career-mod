#include "runtime/police_runtime.hpp"

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "core/logger.hpp"
#include "core/vector3.hpp"
#include "hud/constants/hud_constants.hpp"
#include "nfs/mw05/addresses.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/race_status.hpp"
#include "nfs/vehicle.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace cpa::runtime
{
using nfs::GRaceStatusView;
using nfs::ISimableView;
using nfs::IVehicleView;

using namespace cpa::hooks;

void PoliceRuntime::LogMessage(const char* message)
{
    Instance().DebugWrite(message);
}

bool PoliceRuntime::EnsurePoliceCareerIconResource()
{
    return Instance().m_careerComponent.LzcResourceLoaderInstalled() && Instance().m_careerComponent.LzcResourceLoader()
           .EnsurePoliceCareerIconQueued();
}

void PoliceRuntime::OnPoliceCareerIconResourceReady()
{
    Instance().m_careerComponent.PoliceCareerMenu().OnIconResourceReady();
}

void CPA_CDECL PoliceRuntime::HookSetSoundControlFlag(int enabled, int flagIndex, int source)
{
    Instance().m_audioComponent.OnSetSoundControlFlag(enabled, flagIndex, source);
}

void CPA_THISCALL PoliceRuntime::HookHudTick(void* self, std::uint32_t argument1, std::uint32_t argument2)
{
    Instance().m_hudComponent.OnHudTick(self, argument1, argument2);
}

void* CPA_FASTCALL PoliceRuntime::HookHudPackageLoad(
    void* manager,
    void*,
    const char* packageName,
    std::uint32_t category
)
{
    return Instance().m_hudComponent.OnHudPackageLoad(manager, packageName, category);
}

bool CPA_FASTCALL PoliceRuntime::HookFEPackageStartup(void* package, void*, void* gameInterface)
{
    return Instance().m_careerComponent.OnFEPackageStartup(package, gameInterface);
}

void CPA_THISCALL PoliceRuntime::HookCarSelectRefresh(void* self)
{
    Instance().m_careerComponent.OnCarSelectRefresh(self);
}

void CPA_FASTCALL PoliceRuntime::HookCarSelectNotify(
    void* self,
    void*,
    std::uint32_t message,
    void* object,
    std::uint32_t param1,
    std::uint32_t param2
)
{
    Instance().m_careerComponent.OnCarSelectNotify(self, message, object, param1, param2);
}

void* CPA_THISCALL PoliceRuntime::HookFindInterface(void* interfaceList, void* handle)
{
    return Instance().m_pursuitComponent.OnFindInterface(interfaceList, handle);
}

void CPA_CDECL PoliceRuntime::RegisterPolicePlayerWithNewPursuitTask(void* pursuitTask, std::uint32_t nativeAddResult)
{
    Instance().m_pursuitComponent.OnRegisterPolicePlayerWithNewPursuitTask(pursuitTask, nativeAddResult);
}

void CPA_THISCALL PoliceRuntime::HookCopManagerUpdate(void* manager)
{
    Instance().m_pursuitComponent.OnCopManagerUpdate(manager);
}

int CPA_THISCALL PoliceRuntime::HookPursuitSupportRequest(void* pursuit)
{
    return Instance().m_backupComponent.OnPursuitSupportRequest(pursuit);
}

void CPA_THISCALL PoliceRuntime::HookSoundAiSyncPursuit(void* soundAi)
{
    Instance().m_audioComponent.OnSoundAiSyncPursuit(soundAi);
}

void CPA_THISCALL PoliceRuntime::HookSoundAiUpdateVoiceActors(void* soundAi)
{
    Instance().m_audioComponent.OnSoundAiUpdateVoiceActors(soundAi);
}

void CPA_THISCALL PoliceRuntime::HookSoundAiUpdatePoliceVehicles(void* soundAi)
{
    Instance().m_audioComponent.OnSoundAiUpdatePoliceVehicles(soundAi);
}

void CPA_THISCALL PoliceRuntime::HookMusicFlowSetControl(void* musicFlow, const void* message)
{
    Instance().m_audioComponent.OnMusicFlowSetControl(musicFlow, message);
}

void CPA_THISCALL PoliceRuntime::HookMusicFlowStopInteractive(void* musicFlow)
{
    Instance().m_audioComponent.OnMusicFlowStopInteractive(musicFlow);
}

void CPA_THISCALL PoliceRuntime::HookMusicFlowStartLicensed(void* musicFlow, std::uint32_t eventId)
{
    Instance().m_audioComponent.OnMusicFlowStartLicensed(musicFlow, eventId);
}

void CPA_THISCALL PoliceRuntime::HookEaxCopLostVisual(void* eaxCop)
{
    Instance().m_audioComponent.OnEaxCopLostVisual(eaxCop);
}

void CPA_THISCALL PoliceRuntime::HookMinimapTick(void* self, void* player)
{
    Instance().m_hudComponent.OnMinimapTick(self, player);
}

void CPA_THISCALL PoliceRuntime::HookRacerBustedUpdateRanks(void* nativeStatus)
{
    // Race -> freeroam can leave racers in GRaceStatus after its parameters
    // are cleared. Native 0x005FDEB5 dereferences those parameters unchecked.
    // This tail-jump hook runs AFTER native bust flags and timer updates;
    // returning still lets AIPursuit execute its native ForceStop call.
    if (!GRaceStatusView(nativeStatus).GetParameters())
    {
        Instance().DebugWrite("racer busted: skipped race rank update without race parameters");
        return;
    }
    using UpdateRanksFn = void(CPA_THISCALL*)(void*);
    reinterpret_cast<UpdateRanksFn>(GameMemory::Rebase(game::address::function::RaceStatusUpdateRanks))(nativeStatus);
}

bool CPA_THISCALL PoliceRuntime::HookBuildVehicleAudioSnapshot(
    game::ActiveVehicleAudioComponent* component,
    game::VehicleAudioSnapshot* snapshot
)
{
    return Instance().m_audioComponent.OnBuildVehicleAudioSnapshot(component, snapshot);
}

void CPA_THISCALL PoliceRuntime::HookInitializeCarSfxContainer(void* self, std::uint32_t componentMask)
{
    Instance().m_audioComponent.OnInitializeCarSfxContainer(self, componentMask);
}

void CPA_THISCALL PoliceRuntime::HookCarSfxSirenBind(void* self, void* owner)
{
    Instance().m_audioComponent.OnCarSfxSirenBind(self, owner);
}

void CPA_THISCALL PoliceRuntime::HookSetCopGoal(void* self, void* requestedTarget, void* requestedSimable)
{
    Instance().m_pursuitComponent.OnSetCopGoal(self, requestedTarget, requestedSimable);
}

void CPA_CDECL PoliceRuntime::HookScriptSpawnCop(
    void* requestedElement,
    const char* vehicleName,
    bool inPursuit,
    bool roadBlock
)
{
    Instance().m_pursuitComponent.OnScriptSpawnCop(requestedElement, vehicleName, inPursuit, roadBlock);
}

bool PoliceRuntime::CameraBarrierFilterEnabled()
{
    auto& self = Instance();
    return self.m_config.m_bIgnoreTrackBarriers && self.m_pursuitComponent.BarrierFilter().IsAppliedTo(
               ISimableView(self.m_pursuitComponent.PlayerSimable())
           );
}

void CPA_CDECL PoliceRuntime::HookKnockoutRacer(void* racerSimable)
{
    Instance().m_raceComponent.OnKnockoutRacer(racerSimable);
}

int CPA_CDECL PoliceRuntime::HookNotifyRaceFinished(void* racerSimable)
{
    return Instance().m_raceComponent.OnNotifyRaceFinished(racerSimable);
}

void CPA_THISCALL PoliceRuntime::HookRacerDriveTaskUpdate(void* task, float dt)
{
    auto& self = Instance();
    // 0x418DF0 stores IVehicle at task+0x3C; 0x42EEAC stores
    // Simable::GetRigidBody() at task+0x48. No task pointers are retained.
    if (GameMemory::IsReadable(task, game::layout::RacerDriveTaskReadableSize))
    {
        void* vehicle = game::Field<void*>(task, game::layout::RacerDriveTaskVehicle);
        for (int i = 0; i < self.m_pursuitComponent.Pursuit().TargetCount(); ++i)
        {
            auto& target = self.m_pursuitComponent.Pursuit().GetTargets()[i];
            if (target.vehicle != vehicle || !target.arrestedInFreeRoam || !self.m_targetingComponent.
                IsCurrentWorldTarget(target, false))
            {
                continue;
            }

            // ForceStop's InstantStop consumer is InputPlayer, not this AI.
            // Apply the same native rigid-body operations explicitly and
            // omit the driving calculation that would accelerate the racer.
            void* body = game::Field<void*>(task, game::layout::RacerDriveTaskRigidBody);
            using SetVectorFn = void(CPA_THISCALL*)(void*, const Vector3*);
            const auto setAngular = GameMemory::VirtualFunction<SetVectorFn>(
                body,
                game::slot::RigidBodySetAngularVelocity
            );
            const auto setLinear = GameMemory::VirtualFunction<SetVectorFn>(
                body,
                game::slot::RigidBodySetLinearVelocity
            );
            if (setAngular && setLinear && GameMemory::IsExecutableAddress(reinterpret_cast<void*>(setAngular)) &&
                GameMemory::IsExecutableAddress(reinterpret_cast<void*>(setLinear)))
            {
                constexpr Vector3 zero{};
                // Matches native 0x68D014..0x68D03D, including call order.
                setAngular(body, &zero);
                setLinear(body, &zero);
                if (!target.arrestPhysicsApplied)
                {
                    static constexpr std::size_t kLineCapacity = 192;
                    char line[kLineCapacity]{};
                    wsprintfA(
                        line,
                        "FREE ROAM arrest physics applied: vehicle=%p task=%p body=%p; driving task suppressed",
                        vehicle,
                        task,
                        body
                    );
                    self.DebugWrite(line);
                    target.arrestPhysicsApplied = true;
                }
            }
            return;
        }
    }
    using UpdateFn = void(CPA_THISCALL*)(void*, float);
    reinterpret_cast<UpdateFn>(GameMemory::Rebase(game::address::function::RacerDriveTaskUpdate))(task, dt);
}

void CPA_THISCALL PoliceRuntime::HookVehicleForceStopOff(void* vehicle, std::uint32_t flags)
{
    auto& self = Instance();
    for (int i = 0; i < self.m_pursuitComponent.Pursuit().TargetCount(); ++i)
    {
        const auto& target = self.m_pursuitComponent.Pursuit().GetTargets()[i];
        if (target.vehicle == vehicle && target.arrestedInFreeRoam && self.m_targetingComponent.IsCurrentWorldTarget(
                target,
                false
            ))
        {
            // Native AI cleanup may release the stop on every update.
            // Preserve arrest bits, but allow other stop owners to release theirs.
            flags &= ~game::vehicle_stop::ArrestedFreeRoam;
            break;
        }
    }
    self.m_hooks.m_pVehicleForceStopOff(vehicle, flags);
}

bool CPA_THISCALL PoliceRuntime::HookMinimapRacerIsActive(void* vehicle)
{
    auto& self = Instance();
    if (!IVehicleView(vehicle).IsActive())
    {
        return false;
    }
    for (int i = 0; i < self.m_pursuitComponent.Pursuit().TargetCount(); ++i)
    {
        const auto& target = self.m_pursuitComponent.Pursuit().GetTargets()[i];
        if (target.vehicle == vehicle && target.arrestedInFreeRoam && target.worldGeneration == self.m_pursuitComponent.
            Lifecycle().GetWorldGeneration())
        {
            return false;
        }
    }
    if (!self.m_hudComponent.Hud().GetState().m_bPoliceMinimapEnabled)
    {
        return true;
    }
    const bool visible = self.m_hudComponent.AnyPoliceHasDirectViewOf(vehicle);
    if (IVehicleView(vehicle).GetSimable().GetNativeObject() == self.m_pursuitComponent.Pursuit().GetSession().
                                                                     activeTarget)
    {
        static DWORD lastLogAt = 0;
        const DWORD now = GetTickCount();
        if (now - lastLogAt >= kMinimapDiagnosticIntervalMs)
        {
            lastLogAt = now;
            static constexpr std::size_t kLineCapacity = 160;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "minimap target visibility: vehicle=%p directView=%d marker=%s",
                vehicle,
                visible ? 1 : 0,
                visible ? "shown" : "hidden"
            );
            self.DebugWrite(line);
        }
    }
    return visible;
}

void CPA_THISCALL PoliceRuntime::HookMinimapUpdatePolice(void* minimap, void* vehicle)
{
    auto& self = Instance();
    using UpdateFn = void(CPA_THISCALL*)(void*, void*);
    const auto update = reinterpret_cast<UpdateFn>(GameMemory::Rebase(game::address::function::UpdateMinimapPoliceVehicle));
    if (!self.m_hudComponent.Hud().GetState().m_bPoliceMinimapEnabled)
    {
        update(minimap, vehicle);
        return;
    }
    // The native police-marker pass reads this byte at 579E48h,
    // 579EE5h and 579FE3h's preceding gate. It bypasses both the
    // player's pursuit/cooldown gate and individual cop detection gates.
    // Scope the override to this drawing call, never the whole HUD tick.
    auto& showAll = *reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::global::MinimapShowAllPolice));
    const auto saved = showAll;
    showAll = 1;
    update(minimap, vehicle);
    showAll = saved;
}

GameHookCallbacks PoliceRuntime::CreateHookCallbacks()
{
    GameHookCallbacks callbacks;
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

bool PoliceRuntime::PrepareInterfaces()
{
    return Instance().m_pursuitComponent.PreparePlayerInterfaceHandles();
}

void PoliceRuntime::OnMusicStopOriginalReady()
{
    auto& self = Instance();
    self.m_audioComponent.InteractiveMusic().SetStopInteractiveOriginal(self.m_hooks.m_pMusicFlowStopInteractive);
}
} // namespace cpa::runtime
