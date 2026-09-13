#include "runtime/platform_system.hpp"
#include "game/game.hpp"
#include "nfs/mw05/types.hpp"

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "core/logger.hpp"
#include "core/vector3.hpp"
#include "hud/constants/hud_constants.hpp"
#include "nfs/mw05/addresses.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/race_status.hpp"
#include "nfs/hud_minimap.hpp"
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

void CPlatformSystem::LogMessage(const char* message)
{
    g_pGame->pPlatform->DebugWrite(message);
}

bool CPlatformSystem::EnsurePoliceCareerIconResource()
{
    return g_pGame->pResources->IsInstalled() && g_pGame->pResources->EnsurePoliceCareerIconQueued();
}

void CPlatformSystem::OnPoliceCareerIconResourceReady()
{
    g_pGame->pFrontend->PoliceCareerMenu().OnIconResourceReady();
}

void CPA_CDECL CPlatformSystem::HookSetSoundControlFlag(int enabled, int flagIndex, int source)
{
    g_pGame->pSound->OnSetSoundControlFlag(enabled, flagIndex, source);
}

void CPA_THISCALL CPlatformSystem::HookHudTick(void* self, std::uint32_t argument1, std::uint32_t argument2)
{
    g_pGame->pHUD->OnHudTick(self, argument1, argument2);
}

void* CPA_FASTCALL CPlatformSystem::HookHudPackageLoad(
    void* manager,
    void*,
    const char* packageName,
    std::uint32_t category
)
{
    return g_pGame->pHUD->OnHudPackageLoad(manager, packageName, category);
}

bool CPA_FASTCALL CPlatformSystem::HookFEPackageStartup(void* package, void*, void* gameInterface)
{
    return g_pGame->pFrontend->OnPackageStartup(package, gameInterface);
}

void CPA_THISCALL CPlatformSystem::HookCarSelectRefresh(void* self)
{
    g_pGame->pCareer->OnCarSelectRefresh(self);
}

void CPA_FASTCALL CPlatformSystem::HookCarSelectNotify(
    void* self,
    void*,
    std::uint32_t message,
    void* object,
    std::uint32_t param1,
    std::uint32_t param2
)
{
    g_pGame->pCareer->OnCarSelectNotify(self, message, object, param1, param2);
}

void* CPA_THISCALL CPlatformSystem::HookFindInterface(void* interfaceList, void* handle)
{
    return g_pGame->pPursuit->OnFindInterface(interfaceList, handle);
}

void CPA_CDECL CPlatformSystem::RegisterPolicePlayerWithNewPursuitTask(
    native::IPursuit* pursuitTask,
    std::uint32_t nativeAddResult
)
{
    g_pGame->pPursuit->OnRegisterPolicePlayerWithNewPursuitTask(pursuitTask, nativeAddResult);
}

void CPA_THISCALL CPlatformSystem::HookCopManagerUpdate(native::AICopManager* manager)
{
    g_pGame->pPursuit->OnCopManagerUpdate(manager);
}

int CPA_THISCALL CPlatformSystem::HookPursuitSupportRequest(native::IPursuit* pursuit)
{
    return g_pGame->pPursuit->pBackup->OnPursuitSupportRequest(pursuit);
}

native::Attrib::Gen::pursuitlevels* CPA_THISCALL CPlatformSystem::HookContingentProfile(void* pursuitPrimary)
{
    auto* pursuit = reinterpret_cast<native::IPursuit*>(
        static_cast<std::uint8_t*>(pursuitPrimary) + game::layout::PursuitInterfaceOffset);
    return g_pGame->pPursuit->pBackup->GetContingentProfile(pursuit);
}

bool CPA_THISCALL CPlatformSystem::HookContingentUsesHeatBudget(native::IPursuit* pursuit)
{
    return g_pGame->pPursuit->pBackup->ContingentUsesHeatBudget(pursuit);
}

const char* CPA_THISCALL CPlatformSystem::HookPursuitCopRequest(native::IPursuit* pursuit)
{
    const char* model = g_pGame->pPlatform->Hooks().m_pPursuitCopRequest(pursuit);
    g_pGame->pPursuit->pBackup->ObserveCopRequest(pursuit, model);
    return model;
}

bool CPA_THISCALL CPlatformSystem::HookPlacePursuitCop(native::AICopManager* manager, native::IPursuit* pursuit,
                                                     native::IVehicle* vehicle)
{
    const bool placed = g_pGame->pPlatform->Hooks().m_pPlacePursuitCop(manager, pursuit, vehicle);
    g_pGame->pPursuit->pBackup->ObserveCopPlacement(pursuit, placed);
    return placed;
}

void CPA_THISCALL CPlatformSystem::HookSoundAiSyncPursuit(void* soundAi)
{
    g_pGame->pSound->OnSoundAiSyncPursuit(soundAi);
}

void CPA_THISCALL CPlatformSystem::HookSoundAiUpdateVoiceActors(void* soundAi)
{
    g_pGame->pSound->OnSoundAiUpdateVoiceActors(soundAi);
}

void CPA_THISCALL CPlatformSystem::HookSoundAiUpdatePoliceVehicles(void* soundAi)
{
    g_pGame->pSound->OnSoundAiUpdatePoliceVehicles(soundAi);
}

void CPA_THISCALL CPlatformSystem::HookMusicFlowSetControl(void* musicFlow, const void* message)
{
    g_pGame->pSound->OnMusicFlowSetControl(musicFlow, message);
}

void CPA_THISCALL CPlatformSystem::HookMusicFlowStopInteractive(void* musicFlow)
{
    g_pGame->pSound->OnMusicFlowStopInteractive(musicFlow);
}

void CPA_THISCALL CPlatformSystem::HookMusicFlowStartLicensed(void* musicFlow, std::uint32_t eventId)
{
    g_pGame->pSound->OnMusicFlowStartLicensed(musicFlow, eventId);
}

void CPA_THISCALL CPlatformSystem::HookEaxCopLostVisual(void* eaxCop)
{
    g_pGame->pSound->OnEaxCopLostVisual(eaxCop);
}

void CPA_THISCALL CPlatformSystem::HookMinimapTick(void* self, void* player)
{
    g_pGame->pHUD->OnMinimapTick(self, player);
}

void CPA_THISCALL CPlatformSystem::HookRacerBustedUpdateRanks(native::GRaceStatus* nativeStatus)
{
    g_pGame->pRace->OnRacerBustedUpdateRanks(nativeStatus);
}

bool CPA_THISCALL CPlatformSystem::HookBuildVehicleAudioSnapshot(
    game::ActiveVehicleAudioComponent* component,
    game::VehicleAudioSnapshot* snapshot
)
{
    return g_pGame->pSound->OnBuildVehicleAudioSnapshot(component, snapshot);
}

void CPA_THISCALL CPlatformSystem::HookInitializeCarSfxContainer(void* self, std::uint32_t componentMask)
{
    g_pGame->pSound->OnInitializeCarSfxContainer(self, componentMask);
}

void CPA_THISCALL CPlatformSystem::HookCarSfxSirenBind(void* self, void* owner)
{
    g_pGame->pSound->OnCarSfxSirenBind(self, owner);
}

void CPA_THISCALL CPlatformSystem::HookSetCopGoal(
    native::IPursuitAI* self,
    native::AITarget* requestedTarget,
    native::ISimable* requestedSimable
)
{
    g_pGame->pPursuit->OnSetCopGoal(self, requestedTarget, requestedSimable);
}

void CPA_CDECL CPlatformSystem::HookScriptSpawnCop(
    void* requestedElement,
    const char* vehicleName,
    bool inPursuit,
    bool roadBlock
)
{
    g_pGame->pPursuit->OnScriptSpawnCop(requestedElement, vehicleName, inPursuit, roadBlock);
}

bool CPlatformSystem::CameraBarrierFilterEnabled()
{
    auto& self = *g_pGame->pPlatform;
    return self.m_config.m_bIgnoreTrackBarriers && g_pGame->pPhysics->pPlayerBarriers->IsAppliedTo(
               g_pGame->pVehicles->GetSimable(g_pGame->pPlayer->GetSimable().GetNativeObject())
           );
}

void CPA_CDECL CPlatformSystem::HookKnockoutRacer(native::ISimable* racerSimable)
{
    g_pGame->pRace->OnKnockoutRacer(racerSimable);
}

int CPA_CDECL CPlatformSystem::HookNotifyRaceFinished(native::ISimable* racerSimable)
{
    return g_pGame->pRace->OnNotifyRaceFinished(racerSimable);
}

void CPA_THISCALL CPlatformSystem::HookRacerDriveTaskUpdate(void* task, float dt)
{
    g_pGame->pPursuit->OnRacerDriveTaskUpdate(task, dt);
}

void CPA_THISCALL CPlatformSystem::HookVehicleForceStopOff(native::IVehicle* vehicle, std::uint32_t flags)
{
    g_pGame->pPursuit->OnVehicleForceStopOff(vehicle, flags);
}

bool CPA_THISCALL CPlatformSystem::HookMinimapRacerIsActive(native::IVehicle* vehicle)
{
    return g_pGame->pHUD->OnMinimapRacerIsActive(vehicle);
}

void CPA_THISCALL CPlatformSystem::HookMinimapUpdatePolice(void* minimap, native::IVehicle* vehicle)
{
    g_pGame->pHUD->OnMinimapUpdatePolice(minimap, vehicle);
}

GameHookCallbacks CPlatformSystem::CreateHookCallbacks()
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
    callbacks.HookContingentProfile = &HookContingentProfile;
    callbacks.HookContingentUsesHeatBudget = &HookContingentUsesHeatBudget;
    callbacks.HookPursuitCopRequest = &HookPursuitCopRequest;
    callbacks.HookPlacePursuitCop = &HookPlacePursuitCop;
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

bool CPlatformSystem::PrepareInterfaces()
{
    return g_pGame->pPursuit->PreparePlayerInterfaceHandles();
}

void CPlatformSystem::OnMusicStopOriginalReady()
{
    auto& self = *g_pGame->pPlatform;
    g_pGame->pSound->pMusic->SetStopInteractiveOriginal(self.m_hooks.m_pMusicFlowStopInteractive);
}
} // namespace cpa::runtime
