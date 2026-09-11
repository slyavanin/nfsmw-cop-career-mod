#pragma once

#include "nfs/mw05/constants.hpp"

#include "nfs/collision_filters.hpp"

#include <windows.h>

#include <cstddef>
#include <cstdint>

#include "audio/police_siren.hpp"
#include "audio/police_pursuit_music.hpp"
#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "contracts/ability_key_binding.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/police_hud.hpp"
#include "nfs/cop_manager.hpp"
#include "career/frontend_career.hpp"
#include "nfs/freeroam_racers.hpp"
#include "nfs/icon_scroller_menu_framework.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/hud_minimap.hpp"
#include "nfs/hud_widgets.hpp"
#include "nfs/interactive_music.hpp"
#include "career/police_career_menu.hpp"
#include "career/police_career_profile.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/race_status.hpp"
#include "nfs/vehicle.hpp"
#include "player/police_player.hpp"
#include "pursuit/police_player_session.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/police_pursuit_request_target.hpp"
#include "pursuit/player_attachable.hpp"
#include "pursuit/player_pursuit_ai.hpp"
#include "pursuit/police_pursuit.hpp"
#include "pursuit/racer_heat_controller.hpp"
#include "pursuit/pursuit_target.hpp"
#include "race/police_race.hpp"
#include "race/police_race_controller.hpp"
#include "resources/lzc_resource_loader.hpp"
#include "runtime/police_configuration.hpp"
#include "runtime/police_player_lifecycle.hpp"
#include "runtime/police_world.hpp"
#include "hooks/game_hook_installer.hpp"
#include "hooks/ability_key_patcher.hpp"

namespace cpa::runtime {

using PursuitTargetContext = cpa::PursuitTarget;
using cpa::nfs::PursuitStatus;
using cpa::nfs::IPursuitView;
using cpa::nfs::CHudMinimap;
using cpa::nfs::CHudWidgetArray;
using cpa::nfs::CInteractiveMusicFlow;
using cpa::career::CFrontendCareer;
using cpa::nfs::CMainMenuFramework;
using cpa::career::CPoliceCareerMenu;
using cpa::career::CPoliceCareerProfile;
using cpa::nfs::CIconScrollerMenuFramework;
using cpa::nfs::SoundAiFacade;
using cpa::nfs::CAICopManager;
using cpa::nfs::IVehicleAIView;
using cpa::nfs::GRaceStatusView;
using cpa::nfs::ISimableView;
using cpa::nfs::IVehicleView;

class PoliceRuntime final {
public:
    static PoliceRuntime& Instance();
    DWORD Initialize();

private:
    PoliceRuntime() = default;
    PoliceRuntime(const PoliceRuntime&) = delete;
    PoliceRuntime& operator=(const PoliceRuntime&) = delete;

    void DebugWrite(const char* message);
    static void LogMessage(const char* message);
    static bool EnsurePoliceCareerIconResource();
    static void OnPoliceCareerIconResourceReady();
    static void CPA_CDECL HookSetSoundControlFlag(
        int enabled, int flagIndex, int source);
    static void CPA_THISCALL HookHudTick(
        void* self, std::uint32_t argument1,
        std::uint32_t argument2);
    static void* CPA_FASTCALL HookHudPackageLoad(
        void* manager, void*, const char* packageName,
        std::uint32_t category);
    static bool CPA_FASTCALL HookFEPackageStartup(
        void* package, void*, void* gameInterface);
    static void CPA_THISCALL HookCarSelectRefresh(
        void* self);
    static void CPA_FASTCALL HookCarSelectNotify(
        void* self, void*, std::uint32_t message,
        void* object, std::uint32_t param1,
        std::uint32_t param2);
    static void* CPA_THISCALL HookFindInterface(
        void* interfaceList, void* handle);
    static void CPA_CDECL RegisterPolicePlayerWithNewPursuitTask(
        void* pursuitTask, std::uint32_t nativeAddResult);
    static void CPA_THISCALL HookCopManagerUpdate(void* manager);
    static int CPA_THISCALL HookPursuitSupportRequest(
        void* pursuit);
    static void CPA_THISCALL HookSoundAiSyncPursuit(void* soundAi);
    static void CPA_THISCALL HookSoundAiUpdateVoiceActors(void* soundAi);
    static void CPA_THISCALL HookSoundAiUpdatePoliceVehicles(
        void* soundAi);
    static void CPA_THISCALL HookMusicFlowSetControl(
        void* musicFlow, const void* message);
    static void CPA_THISCALL HookMusicFlowStopInteractive(
        void* musicFlow);
    static void CPA_THISCALL HookMusicFlowStartLicensed(
        void* musicFlow, std::uint32_t eventId);
    static void CPA_THISCALL HookEaxCopLostVisual(void* eaxCop);
    static void CPA_THISCALL HookMinimapTick(
        void* self, void* player);
    static void CPA_THISCALL HookRacerBustedUpdateRanks(void* nativeStatus);
    static bool CPA_THISCALL HookBuildVehicleAudioSnapshot(
        game::ActiveVehicleAudioComponent* component,
        game::VehicleAudioSnapshot* snapshot);
    static void CPA_THISCALL HookInitializeCarSfxContainer(
        void* self, std::uint32_t componentMask);
    static void CPA_THISCALL HookCarSfxSirenBind(
        void* self, void* owner);
    static void CPA_THISCALL HookSetCopGoal(
        void* self, void* requestedTarget,
        void* requestedSimable);
    static void CPA_CDECL HookScriptSpawnCop(
        void* requestedElement, const char* vehicleName,
        bool inPursuit, bool roadBlock);
    static bool CameraBarrierFilterEnabled();
    static void CPA_CDECL HookKnockoutRacer(void* racerSimable);
    static int CPA_CDECL HookNotifyRaceFinished(
        void* racerSimable);
    std::uintptr_t Rebase(std::uintptr_t preferredAddress);
    bool IsReadable(const void* ptr, std::size_t size = sizeof(void*));
    void DebugAudioState(
        const char* owner, const game::VehicleAudioState* state);
    void DebugSirenController(
        const char* label, const game::CarSfxSiren* controller,
        const game::CarSfxContainer* owner);
    void DebugSirenMixer(
        const game::SirenMixerControls* mixer,
        const game::AudioVoice* voice);
    template <typename Fn>
    Fn VirtualFunction(void* object, std::size_t slot) {
        return cpa::GameMemory::VirtualFunction<Fn>(object, slot);
    }

    void SynchronizePlayerPursuitSight();
    void LogPlayerPursuitTelemetry(DWORD now);
    void DetachPlayerFromPursuit(
        bool preserveTargetSwitch = false);
    void Acquire(void* target, void* simable);
    void Clear(void* target);
    void* PlayerSimable();
    bool RaceIsActive();
    void* RaceParameters();
    int CurrentRaceType();
    bool PoliceArrestRaceActive();
    bool PolicePlayerDrivingSessionActive();
    bool PoliceRuntimeHooksActive();
    void ResetPoliceBackupObservation();
    void BeginBackupCountdown(
        void* pursuit, int liveUnits, DWORD now);
    void ResetPendingBackupCountdown();
    float BackupCountdownSeconds(
        void* pursuit, DWORD now) const;
    void AppendBackupCountdownToHudText(
        char* text, int textCapacity,
        void* pursuit, DWORD now) const;
    bool ReleasePoliceBackupCapacityLease();
    bool EnsurePoliceBackupCapacity(
        const CAICopManager& manager);
    bool DispatchPoliceBackupAtSafeTransform(
        void* targetSimable, int attempt);
    void SynchronizePoliceBackup(
        void* nativeManager,
        bool mayDispatchFallback = false);
    int OnPursuitSupportRequest(void* pursuit);
    void CancelOutgoingPolicePlayerPursuitRequest(
        void* manager);
    void CompletePoliceWorldTransitionCleanup();
    void ApplyPlayerBarrierFilter();
    void RestorePlayerBarrierFilter();
    bool PolicePlayerMode(void** playerVehicleOut, void** playerSimableOut);
    SPolicePlayerFrameContext CapturePolicePlayerFrame();
    bool PoliceRaceFeaturesEnabled();
    bool IsRaceOpponent(
        void* racerSimable, void* playerSimable);
    bool IsResolvedRaceOpponent(void* racerSimable);
    PoliceRaceRoster ReadPoliceRaceRoster(
        void* playerSimable);
    bool RacerInfoAllowsTarget(void* simable);
    bool IsUsableRacer(void* wantedSimable);
    float DistanceSquared(const Vector3& a, const Vector3& b);
    bool IsRacerDetected(
        void* playerVehicle, const PursuitTargetContext& target);
    void UpdatePlayerPursuitObservation(
        void* playerVehicle, DWORD now);
    void* CopManager();
    bool ReadCopManagerPoliceRoster(
        void* manager, void*** data, int* capacity, int* count);
    bool IsVehicleInCopManagerPoliceRoster(
        void* manager, void* vehicle, int* rosterCount = nullptr);
    void LogPlayerSoundAiRegistration(
        const cpa::SoundAiRegistrationUpdate& update,
        int rosterBefore, int rosterAfter);
    void SynchronizePlayerSoundAiRegistration(
        void* playerVehicle, void* playerSimable,
        bool registrationAllowed);
    bool PlayerHasPursuitSight(void* pursuit);
    void SynchronizePoliceRadioContext();
    void StopPolicePursuitMusic(bool preserveContinuation = false);
    void SynchronizePolicePursuitMusic(
        void* playerVehicle,
        bool policeArrestRace);
    void SynchronizePoliceBullhorn(
        void* playerVehicle, DWORD now);
    void SynchronizeSuspectObservations(DWORD now);
    void OnSoundAiSyncPursuit(void* soundAi);
    void SynchronizePlayerSpeechContext(void* soundAi);
    void OnSoundAiUpdateVoiceActors(void* soundAi);
    void OnSoundAiUpdatePoliceVehicles(void* soundAi);
    void OnMusicFlowSetControl(
        void* musicFlow, const void* message);
    void OnMusicFlowStopInteractive(void* musicFlow);
    void OnMusicFlowStartLicensed(
        void* musicFlow, std::uint32_t eventId);
    void OnEaxCopLostVisual(void* eaxCop);
    bool ClearPlayerLocalOffenderPursuitLink(
        void* playerVehicle);
    bool ValidatePolicePlayerOwnership(
        void* playerVehicle);
    bool PreparePolicePlayerRequest(
        void* playerVehicle, void* playerSimable);
    void ReleasePolicePlayerRequestState();
    bool ShouldRetainPolicePlayerPursuitMembership(
        void* playerVehicle);
    void ReconcilePolicePlayerPursuitMembership(
        void* playerVehicle);
    void SynchronizePolicePlayerPursuit(
        void* playerVehicle, DWORD now);
    bool DispatchNativeCopToSpeedingRacer(
        void* playerVehicle, void* playerSimable,
        PursuitTargetContext& offender);
    void* ResolveExistingPursuitForTarget(
        PursuitTargetContext& offender);
    bool JoinExistingPursuitTarget(
        void* playerVehicle, void* playerSimable,
        PursuitTargetContext& offender,
        DWORD now);
    void UpdateSpeedingRacerDetection(
        void* playerVehicle, void* playerSimable, DWORD now);
    PursuitTargetContext* FindPursuitTarget(void* simable);
    void ObservePoliceRacePursuitContinuation();
    bool SuspendPoliceRacePursuit(
        EPolicePursuitTransitionReason reason,
        DWORD now);
    PursuitTargetContext*
    ResolveContinuedPursuitTarget();
    bool UpdateContinuedPursuit(
        void* playerVehicle,
        void* playerSimable,
        DWORD now);
    bool IsSelectablePursuitTarget(
        const PursuitTargetContext& target,
        bool policeRace);
    PursuitTargetContext* SelectNextPursuitTarget(
        bool policeRace);
    void RestorePreviousPursuitTarget(
        void* playerVehicle,
        void* playerSimable,
        void* previousTarget,
        bool policeRace);
    void UpdatePursuitTargetSelection(
        void* playerVehicle,
        void* playerSimable,
        bool policeRace,
        DWORD now);
    void RefreshPursuitTargets(
        void* playerVehicle, void* playerSimable);
    void* SelectStableRacer(void* playerVehicle);
    game::ActiveVehicleAudioComponent** ActiveVehicleComponents(
        int* countOut);
    bool IsTargetPresentInCurrentComponents(
        const PursuitTargetContext& target);
    bool IsCurrentWorldTarget(
        const PursuitTargetContext& target,
        bool requireStable = true);
    const PursuitTargetContext* PreviousTarget(
        void* simable, void* vehicle,
        std::uint32_t worldGeneration);
    bool VehicleCanBePursued(void* vehicle);
    void RefreshFreeRoamTargets(
        void* playerVehicle, void* playerSimable);
    void SynchronizeRacerHeat();
    bool IsPoliceVehicle(void* vehicle, void* ai);
    PursuitTargetContext* SelectBalancedTarget(
        void* copVehicle,
        bool actionableViolationOnly = false);
    void AssignCopGoal(void* ai, PursuitTargetContext* target);
    void RefreshNativePursuitState();
    void RepairCopTargets(void* playerSimable);
    void RetargetAllCops(
        void* playerVehicle, void* playerSimable, void* racer);
    void InstallAbilityKeyPatches();
    void SetPolicePlayerMinimapClassification(bool enabled);
    void ApplyPolicePlayerMinimapStyle(
        CHudMinimap& minimap);
    static void CPA_THISCALL HookRacerDriveTaskUpdate(void* task, float dt);
    bool InstallOffRoadPerpetratorGuard();
    bool InstallRacerDriveTaskArrestHook();
    static void CPA_THISCALL HookVehicleForceStopOff(
        void* vehicle, std::uint32_t flags);
    bool InstallVehicleForceStopOffHook();
    void ResetBustedAiStopState();
    void EnforceFreeRoamArrests(DWORD now);
    float ArrestRewardHeat(const PursuitTargetContext& target);
    void RecordPlayerArrest(const PursuitTargetContext& target, float heat);
    void FormatPoliceTargetLabel(const PursuitTargetContext& target, char* text, std::size_t size);
    void UpdateBustedAiRacerControl(DWORD now, bool debugArrest = false);
    void FinalizePoliceRace(
        void* playerSimable, bool victory);
    void ShowPendingPostRaceResults(CHudWidgetArray& hud);
    void ResolveLastKnockoutRacer(void* playerSimable);
    bool UpdatePoliceRaceObjective(
        void* playerVehicle,
        void* playerSimable,
        DWORD now);
    void UpdatePlayerPoliceLights(
        void* playerVehicle, bool active);
    bool PlayerPursuitPresentationActive();
    bool PolicePlayerEmergencyEquipmentActive();
    void UpdateController();
    void LogFocusedTarget(const PursuitTargetContext* target);
    bool BuildPoliceHudPanelText(
        char* text, int textCapacity,
        PursuitTargetContext** displayedTarget);
    void UpdatePoliceHudPanel(
        CHudWidgetArray& hud);
    void UpdateNativePolicePursuitBoardModel(
        CHudWidgetArray& hud);
    void ApplyPursuitHud(
        CHudWidgetArray& hud);
    bool IsCarSfxSiren(const game::CarSfxComponent* component);
    game::CarSfxContainer* FindPlayerCarSfxContainer(
        game::VehicleAudioState* audioState);
    std::uint32_t BuildCarSfxComponentKey(
        int ownerType, int channel, int componentBit);
    bool EnsurePlayerSiren(
        game::CarSfxContainer* owner,
        game::VehicleAudioState* audioState);
    bool IsGameAudioPaused();
    void SubmitPlayerSirenMixer();
    void SetPlayerSirenMixerMuted(bool shouldMute);
    int PlayerSirenVolumePercent();
    float PlayerSirenTimeScale();
    bool UpdatePlayerSirenPitch();
    void UpdatePlayerSirenMixer();
    void OnSetSoundControlFlag(
        int enabled, int flagIndex, int source);
    void UpdatePoliceSirenBackingState();
    void OnHudTick(
        void* self, std::uint32_t argument1, std::uint32_t argument2);
    bool ActivatePoliceHudPackage(
        void* manager,
        std::uint32_t category);
    void TryActivatePendingPoliceHud();
    void* OnHudPackageLoad(
        void* manager, const char* packageName,
        std::uint32_t category);
    bool OnFEPackageStartup(
        void* package, void* gameInterface);
    void OnCarSelectRefresh(void* self);
    void OnCarSelectNotify(
        void* self, std::uint32_t message,
        void* object, std::uint32_t param1,
        std::uint32_t param2);
    void* OnFindInterface(
        void* interfaceList, void* handle);
    void AcceptNativePolicePlayerRegistration(
        void* pursuitTask, void* playerVehicle,
        bool nativeAddSucceeded);
    void OnRegisterPolicePlayerWithNewPursuitTask(
        void* pursuitTask, std::uint32_t nativeAddResult);
    void OnCopManagerUpdate(void* manager);
    bool AnyPoliceHasDirectViewOf(void* vehicle);
    static bool CPA_THISCALL HookMinimapRacerIsActive(void* vehicle);
    bool InstallArrestedRacerMinimapHook();
    static void CPA_THISCALL HookMinimapUpdatePolice(void* minimap, void* vehicle);
    bool InstallPoliceMinimapVisibilityHook();
    void OnMinimapTick(
        void* self, void* player);
    bool OnBuildVehicleAudioSnapshot(
        game::ActiveVehicleAudioComponent* component,
        game::VehicleAudioSnapshot* snapshot);
    void OnInitializeCarSfxContainer(
        void* self, std::uint32_t componentMask);
    void OnCarSfxSirenBind(void* self, void* owner);
    void ClearLegacyPersonalTarget(void* copGoalThis);
    void OnSetCopGoal(
        void* self, void* requestedTarget, void* requestedSimable);
    void OnScriptSpawnCop(
        void* requestedElement, const char* vehicleName,
        bool inPursuit, bool roadBlock);
    void OnKnockoutRacer(void* racerSimable);
    bool InstallKnockoutRacerDetour();
    int OnNotifyRaceFinished(void* racerSimable);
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
    void WriteRelativeJump(
        std::uint8_t* instruction, const void* destination);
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
    bool PreparePlayerInterfaceHandles();

    static hooks::GameHookCallbacks CreateHookCallbacks();
    static bool PrepareInterfaces();
    static void OnMusicStopOriginalReady();

    // Gameplay subsystems. The plugin coordinates native hooks; each system
    // owns its own lifetime, state and invariants.
    SPoliceConfiguration m_config;
    SPoliceHookState m_hooks;
    hooks::GameHookInstaller m_hookInstaller{m_hooks, CreateHookCallbacks(), &LogMessage};
    SPoliceWorld m_world;
    hooks::AbilityKeyPatcher m_abilityKeyPatcher;
    cpa::nfs::CPlayerBarrierFilter m_barrierFilter;
    cpa::nfs::CFreeroamRacers m_freeroamRacers;
    CPolicePlayerLifecycle m_lifecycle;
    CPolicePlayer m_player{&LogMessage};
    CPolicePursuit m_pursuit;
    CPolicePursuitContinuation m_pursuitContinuation;
    CRacerHeatController m_racerHeat;
    CPoliceRace m_race;
    CPoliceHUD m_hud;
    CPoliceSiren m_siren;
    SoundAiFacade m_soundAi;
    CInteractiveMusicFlow m_interactiveMusic;
    CFrontendCareer m_frontendCareer;
    CMainMenuFramework m_mainMenuFramework;
    CPoliceCareerMenu m_policeCareerMenu;
    CPoliceCareerProfile m_policeCareerProfile;
    CIconScrollerMenuFramework m_iconScrollerMenuFramework;
    CLzcResourceLoader m_lzcResourceLoader;
    void* m_pendingPoliceHudManager = nullptr;
    std::uint32_t m_pendingPoliceHudCategory = game::hud::ResourceCategory;
    bool m_lzcResourceLoaderInstalled = false;
    bool m_policeHudDeferredLogged = false;

};

}  // namespace cpa::runtime
