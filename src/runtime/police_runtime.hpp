#pragma once

#include "nfs/mw05/types.hpp"

#include "audio/audio_component.hpp"
#include "backup/backup_component.hpp"
#include "career/career_component.hpp"
#include "core/calling_conventions.hpp"
#include "hooks/game_hook_installer.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/hud_component.hpp"
#include "nfs/mw05/native.hpp"
#include "pursuit/pursuit_component.hpp"
#include "pursuit/targeting_component.hpp"
#include "race/race_component.hpp"
#include "runtime/types/police_configuration.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime
{
class PoliceRuntime final
{
public:
    static PoliceRuntime& Instance();
    DWORD Initialize();

private:
    PoliceRuntime();
    PoliceRuntime(const PoliceRuntime&) = delete;
    PoliceRuntime& operator=(const PoliceRuntime&) = delete;

    void DebugWrite(const char* message);
    static void LogMessage(const char* message);
    static bool EnsurePoliceCareerIconResource();
    static void OnPoliceCareerIconResourceReady();
    static void CPA_CDECL HookSetSoundControlFlag(int enabled, int flagIndex, int source);
    static void CPA_THISCALL HookHudTick(void* self, std::uint32_t argument1, std::uint32_t argument2);
    static void* CPA_FASTCALL HookHudPackageLoad(void* manager, void*, const char* packageName, std::uint32_t category);
    static bool CPA_FASTCALL HookFEPackageStartup(void* package, void*, void* gameInterface);
    static void CPA_THISCALL HookCarSelectRefresh(void* self);
    static void CPA_FASTCALL HookCarSelectNotify(
        void* self,
        void*,
        std::uint32_t message,
        void* object,
        std::uint32_t param1,
        std::uint32_t param2
    );
    static void* CPA_THISCALL HookFindInterface(void* interfaceList, void* handle);
    static void CPA_CDECL RegisterPolicePlayerWithNewPursuitTask(native::IPursuit* pursuitTask, std::uint32_t nativeAddResult);
    static void CPA_THISCALL HookCopManagerUpdate(native::AICopManager* manager);
    static int CPA_THISCALL HookPursuitSupportRequest(native::IPursuit* pursuit);
    static void CPA_THISCALL HookSoundAiSyncPursuit(void* soundAi);
    static void CPA_THISCALL HookSoundAiUpdateVoiceActors(void* soundAi);
    static void CPA_THISCALL HookSoundAiUpdatePoliceVehicles(void* soundAi);
    static void CPA_THISCALL HookMusicFlowSetControl(void* musicFlow, const void* message);
    static void CPA_THISCALL HookMusicFlowStopInteractive(void* musicFlow);
    static void CPA_THISCALL HookMusicFlowStartLicensed(void* musicFlow, std::uint32_t eventId);
    static void CPA_THISCALL HookEaxCopLostVisual(void* eaxCop);
    static void CPA_THISCALL HookMinimapTick(void* self, void* player);
    static void CPA_THISCALL HookRacerBustedUpdateRanks(native::GRaceStatus* nativeStatus);
    static bool CPA_THISCALL HookBuildVehicleAudioSnapshot(
        game::ActiveVehicleAudioComponent* component,
        game::VehicleAudioSnapshot* snapshot
    );
    static void CPA_THISCALL HookInitializeCarSfxContainer(void* self, std::uint32_t componentMask);
    static void CPA_THISCALL HookCarSfxSirenBind(void* self, void* owner);
    static void CPA_THISCALL HookSetCopGoal(native::IPursuitAI* self, native::AITarget* requestedTarget, native::ISimable* requestedSimable);
    static void CPA_CDECL HookScriptSpawnCop(
        void* requestedElement,
        const char* vehicleName,
        bool inPursuit,
        bool roadBlock
    );
    static bool CameraBarrierFilterEnabled();
    static void CPA_CDECL HookKnockoutRacer(native::ISimable* racerSimable);
    static int CPA_CDECL HookNotifyRaceFinished(native::ISimable* racerSimable);
    static void CPA_THISCALL HookRacerDriveTaskUpdate(void* task, float dt);
    bool InstallOffRoadPerpetratorGuard();
    bool InstallRacerDriveTaskArrestHook();
    static void CPA_THISCALL HookVehicleForceStopOff(native::IVehicle* vehicle, std::uint32_t flags);
    bool InstallVehicleForceStopOffHook();
    static bool CPA_THISCALL HookMinimapRacerIsActive(native::IVehicle* vehicle);
    bool InstallArrestedRacerMinimapHook();
    static void CPA_THISCALL HookMinimapUpdatePolice(void* minimap, native::IVehicle* vehicle);
    bool InstallPoliceMinimapVisibilityHook();
    bool InstallKnockoutRacerDetour();
    bool InstallNotifyRaceFinishedDetour();
    bool InstallScriptSpawnCopDetour();
    bool InstallMusicFlowSetControlDetour();
    bool InstallMusicFlowStopInteractiveDetour();
    bool InstallMusicFlowStartLicensedDetour();
    bool InstallEaxCopLostVisualHook();
    bool InstallSetCopGoalDetour();
    bool InstallHudTickHook();
    bool InstallFEPackageStartupHook();
    bool InstallCarSelectRefreshHook();
    bool InstallCarSelectNotifyHook();
    bool InstallHudPackageLoadHook();
    bool InstallMinimapTickHook();
    bool InstallFindInterfaceHook();
    bool InstallCopManagerAddVehicleHook();
    bool InstallCopManagerUpdateHook();
    bool InstallPursuitSupportRequestHook();
    bool InstallSoundAiSyncPursuitHook();
    bool InstallSoundAiUpdateVoiceActorsHook();
    bool InstallSoundAiUpdatePoliceVehiclesHook();
    bool InstallRacerBustedUpdateRanksHook();
    bool InstallFinalAudioSnapshotHook();
    bool InstallSoundControlFlagHook();
    bool InstallCarSfxSirenBindHook();
    bool InstallCarSfxContainerRecorderHook();
    void LoadConfiguration();
    bool ValidateRacerHeatCapability();
    DWORD InitializeRuntime();
    static hooks::GameHookCallbacks CreateHookCallbacks();
    static bool PrepareInterfaces();
    static void OnMusicStopOriginalReady();

    SPoliceConfiguration m_config;
    SPoliceHookState m_hooks;
    hooks::GameHookInstaller m_hookInstaller{m_hooks, CreateHookCallbacks(), &LogMessage};
    PursuitComponent m_pursuitComponent;
    TargetingComponent m_targetingComponent;
    RaceComponent m_raceComponent;
    AudioComponent m_audioComponent;
    HudComponent m_hudComponent;
    BackupComponent m_backupComponent;
    CareerComponent m_careerComponent;
};
} // namespace cpa::runtime
