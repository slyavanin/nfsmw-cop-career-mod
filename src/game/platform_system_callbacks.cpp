#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
using nfs::GRaceStatusView;
using nfs::ISimableView;
using nfs::IVehicleView;

using namespace cpa::hooks;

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
    callbacks.HookPlaceRoadblock = &HookPlaceRoadblock;
    callbacks.HookVehicleSpawningEnabled = &HookVehicleSpawningEnabled;
    callbacks.KeepRoadblockCar = &KeepRoadblockCar;
    callbacks.HookRacerBustedUpdateRanks = &HookRacerBustedUpdateRanks;
    callbacks.HookRacerDriveTaskUpdate = &HookRacerDriveTaskUpdate;
    callbacks.HookScriptSpawnCop = &HookScriptSpawnCop;
    callbacks.HookStartCopPursuit = &HookStartCopPursuit;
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
} // namespace cpa::runtime
