#pragma once

#include "game/game_hooks.hpp"

namespace cpa
{
struct SPoliceHookState
{
    bool m_bPursuitContingentPolicyInstalled = false;
    hooks::PursuitCopRequestFn m_pPursuitCopRequest = nullptr;
    hooks::PlacePursuitCopFn m_pPlacePursuitCop = nullptr;
    hooks::PlaceRoadblockFn m_pPlaceRoadblock = nullptr;
    hooks::VehicleSpawningEnabledFn m_pVehicleSpawningEnabled = nullptr;
    void* m_pPursuitCopRequestTrampoline = nullptr;
    void* m_pPlacePursuitCopTrampoline = nullptr;
    void* m_pPlaceRoadblockTrampoline = nullptr;
    void* m_pVehicleSpawningEnabledTrampoline = nullptr;
    void* m_pCopCleanupStub = nullptr;
    void* m_pOffRoadPerpetratorGuard = nullptr;
    bool m_bRacerDriveTaskArrestInstalled = false;
    bool m_bArrestedRacerMinimapInstalled = false;
    bool m_bPoliceMinimapVisibilityInstalled = false;
    hooks::VehicleForceStopOffFn m_pVehicleForceStopOff = nullptr;
    hooks::StartCopPursuitFn m_pStartCopPursuit = nullptr;
    hooks::HudTickFn m_pHudTick = nullptr;
    hooks::MinimapTickFn m_pMinimapTick = nullptr;
    hooks::FindInterfaceFn m_pFindInterface = nullptr;
    hooks::BuildVehicleAudioSnapshotFn m_pBuildVehicleAudioSnapshot = nullptr;
    hooks::CarSfxBindFn m_pCarSfxSirenBind = nullptr;
    hooks::InitializeCarSfxContainerFn m_pInitializeCarSfxContainer = nullptr;
    hooks::SetSoundControlFlagFn m_pSetSoundControlFlag = nullptr;
    hooks::ScriptSpawnCopFn m_pScriptSpawnCop = nullptr;
    hooks::KnockoutRacerFn m_pKnockoutRacer = nullptr;
    hooks::NotifyRaceFinishedFn m_pNotifyRaceFinished = nullptr;
    hooks::CopManagerUpdateFn m_pCopManagerUpdate = nullptr;
    hooks::PursuitSupportRequestFn m_pPursuitSupportRequest = nullptr;
    hooks::SoundAiSyncPursuitFn m_pSoundAiSyncPursuit = nullptr;
    hooks::SoundAiSyncPursuitFn m_pSoundAiUpdateVoiceActors = nullptr;
    hooks::SoundAiUpdatePoliceVehiclesFn m_pSoundAiUpdatePoliceVehicles = nullptr;
    hooks::MusicFlowSetControlFn m_pMusicFlowSetControl = nullptr;
    hooks::MusicFlowStopInteractiveFn m_pMusicFlowStopInteractive = nullptr;
    hooks::MusicFlowStartLicensedFn m_pMusicFlowStartLicensed = nullptr;
    hooks::EaxCopLostVisualFn m_pEaxCopLostVisual = nullptr;
    hooks::FEPackageStartupFn m_pFEPackageStartup = nullptr;
    hooks::CarSelectRefreshFn m_pCarSelectRefresh = nullptr;
    hooks::CarSelectNotifyFn m_pCarSelectNotify = nullptr;

    void* m_pStartCopPursuitTrampoline = nullptr;
    void* m_pCarSfxContainerTrampoline = nullptr;
    void* m_pSetSoundControlFlagTrampoline = nullptr;
    void* m_pScriptSpawnCopTrampoline = nullptr;
    void* m_pNotifyRaceFinishedTrampoline = nullptr;
    void* m_pFindInterfaceTrampoline = nullptr;
    void* m_pCopManagerUpdateTrampoline = nullptr;
    void* m_pCopManagerAddVehicleStub = nullptr;
    void* m_pMusicFlowSetControlTrampoline = nullptr;
    void* m_pSoundAiUpdatePoliceVehiclesTrampoline = nullptr;
    void* m_pMusicFlowStopInteractiveTrampoline = nullptr;
    void* m_pMusicFlowStartLicensedTrampoline = nullptr;
    void* m_pFEPackageStartupTrampoline = nullptr;
    void* m_pCarSelectRefreshTrampoline = nullptr;
    void* m_pCarSelectNotifyTrampoline = nullptr;

    bool m_bCarSfxBindInstalled = false;
    bool m_bCarSfxContainerInstalled = false;
    bool m_bFinalAudioSnapshotInstalled = false;
    bool m_bRacerBustedUpdateRanksInstalled = false;
    bool m_bSoundControlFlagInstalled = false;
    bool m_bScriptSpawnCopInstalled = false;
    bool m_bNotifyRaceFinishedInstalled = false;
    bool m_bFindInterfaceInstalled = false;
    bool m_bMinimapInstalled = false;
    bool m_bHudPackageLoadInstalled = false;
    bool m_bHelicopterPerpetratorGuardInstalled = false;
    bool m_bHelicopterPursuitProfileGuardInstalled = false;
    bool m_bCopManagerUpdateInstalled = false;
    bool m_bCopManagerAddVehicleInstalled = false;
    bool m_bPursuitSupportRequestInstalled = false;
    bool m_bRoadblockPlacementInstalled = false;
    bool m_bSoundAiSyncPursuitInstalled = false;
    bool m_bSoundAiUpdateVoiceActorsInstalled = false;
    bool m_bSoundAiUpdatePoliceVehiclesInstalled = false;
    bool m_bMusicFlowSetControlInstalled = false;
    bool m_bMusicFlowStopInteractiveInstalled = false;
    bool m_bMusicFlowStartLicensedInstalled = false;
    bool m_bEaxCopLostVisualInstalled = false;
    bool m_bFEPackageStartupInstalled = false;
    bool m_bCarSelectRefreshInstalled = false;
    bool m_bCarSelectNotifyInstalled = false;
};
} // namespace cpa
