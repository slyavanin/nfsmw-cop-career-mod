#pragma once

#include "hooks/game_hooks.hpp"

namespace cpa
{

struct SPoliceHookState
{
    hooks::SetCopGoalFn m_pSetCopGoal = nullptr;
    hooks::HudTickFn m_pHudTick = nullptr;
    hooks::MinimapTickFn m_pMinimapTick = nullptr;
    hooks::FindInterfaceFn m_pFindInterface = nullptr;
    hooks::BuildVehicleAudioSnapshotFn m_pBuildVehicleAudioSnapshot = nullptr;
    hooks::CarSfxBindFn m_pCarSfxSirenBind = nullptr;
    hooks::InitializeCarSfxContainerFn m_pInitializeCarSfxContainer = nullptr;
    hooks::SetSoundControlFlagFn m_pSetSoundControlFlag = nullptr;
    hooks::ScriptSpawnCopFn m_pScriptSpawnCop = nullptr;
    hooks::NotifyRaceFinishedFn m_pNotifyRaceFinished = nullptr;
    hooks::CopManagerUpdateFn m_pCopManagerUpdate = nullptr;
    hooks::SoundAiSyncPursuitFn m_pSoundAiSyncPursuit = nullptr;

    void* m_pSetCopGoalTrampoline = nullptr;
    void* m_pCarSfxContainerTrampoline = nullptr;
    void* m_pSetSoundControlFlagTrampoline = nullptr;
    void* m_pScriptSpawnCopTrampoline = nullptr;
    void* m_pNotifyRaceFinishedTrampoline = nullptr;
    void* m_pFindInterfaceTrampoline = nullptr;
    void* m_pCopManagerUpdateTrampoline = nullptr;
    void* m_pCopManagerAddVehicleStub = nullptr;

    bool m_bCarSfxBindInstalled = false;
    bool m_bCarSfxContainerInstalled = false;
    bool m_bFinalAudioSnapshotInstalled = false;
    bool m_bSoundControlFlagInstalled = false;
    bool m_bScriptSpawnCopInstalled = false;
    bool m_bNotifyRaceFinishedInstalled = false;
    bool m_bFindInterfaceInstalled = false;
    bool m_bMinimapInstalled = false;
    bool m_bHudPackageLoadInstalled = false;
    bool m_bCopManagerUpdateInstalled = false;
    bool m_bCopManagerAddVehicleInstalled = false;
    bool m_bSoundAiSyncPursuitInstalled = false;
};

} // namespace cpa
