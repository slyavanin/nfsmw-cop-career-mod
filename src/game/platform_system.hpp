#pragma once
#include "platform/sdk.hpp"

namespace game
{
class CARSFX_Container;
class CARSFX_Siren;
} // namespace game

#include "platform/logger.hpp"
#include "game/settings.hpp"

#include "game/game_hook_installer.hpp"
#include "game/police_hook_state.hpp"
#include <NFSMWSDK/Game.MW05/MW05.h>
#include "game/police_configuration.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa
{
class CGame;
enum class ResourceLoadResult;
}

namespace cpa::runtime
{
class CPlatformSystem final
{
    friend class ::cpa::CGame;
    GameMemory m_memory;
    CodePatcher m_patches;
    SettingsLoader m_settings;

public:
    GameMemory* const pMemory = &m_memory;
    CodePatcher* const pPatches = &m_patches;
    SettingsLoader* const pSettings = &m_settings;
    CPlatformSystem() = default;

    SPoliceConfiguration& GetConfiguration()
    {
        return m_config;
    }

    const SPoliceConfiguration& GetConfiguration() const
    {
        return m_config;
    }

    hooks::GameHookInstaller& GetHookInstaller()
    {
        return m_hookInstaller;
    }

    SPoliceHookState& GetHooks()
    {
        return m_hooks;
    }

    const SPoliceHookState& GetHooks() const
    {
        return m_hooks;
    }

private:
    CPlatformSystem(const CPlatformSystem&) = delete;
    CPlatformSystem& operator=(const CPlatformSystem&) = delete;

    static bool EnsurePoliceCareerIconResource();
    static void OnPoliceCareerIconResourceCompleted(ResourceLoadResult result);
    static void NFSMW_CDECL HookSetSoundControlFlag(int enabled, int flagIndex, int source);
    static void NFSMW_THISCALL HookHudTick(
        native::HudWidgetArray* self,
        std::uint32_t argument1,
        std::uint32_t argument2
    );
    static void* NFSMW_FASTCALL HookHudPackageLoad(void* manager, void*, const char* packageName, std::uint32_t category);
    static bool NFSMW_FASTCALL HookFEPackageStartup(void* package, void*, void* gameInterface);
    static void NFSMW_THISCALL HookCarSelectRefresh(void* self);
    static void NFSMW_FASTCALL HookCarSelectNotify(
        void* self,
        void*,
        std::uint32_t message,
        void* object,
        std::uint32_t param1,
        std::uint32_t param2
    );
    static void* NFSMW_THISCALL HookFindInterface(void* interfaceList, void* handle);
    static void NFSMW_CDECL RegisterPolicePlayerWithNewPursuitTask(
        native::IPursuit* pursuitTask,
        std::uint32_t nativeAddResult
    );
    static void NFSMW_THISCALL HookCopManagerUpdate(native::AICopManager* manager);
    static int NFSMW_THISCALL HookPursuitSupportRequest(native::IPursuit* pursuit);
    static bool NFSMW_THISCALL HookPlaceRoadblock(
        native::AICopManager* manager, native::IPursuit* pursuit, int request,
        const void* position, const void* placementContext);
    static bool NFSMW_THISCALL HookVehicleSpawningEnabled(void* service, bool isDespawn);
    static bool NFSMW_CDECL KeepRoadblockCar(native::AICopManager* manager, native::IVehicle* vehicle);
    static native::Attrib::Gen::pursuitlevels* NFSMW_THISCALL HookContingentProfile(void* pursuitPrimary);
    static bool NFSMW_THISCALL HookContingentUsesHeatBudget(native::IPursuit* pursuit);
    static const char* NFSMW_THISCALL HookPursuitCopRequest(native::IPursuit* pursuit);
    static bool NFSMW_THISCALL HookPlacePursuitCop(
        native::AICopManager* manager,
        native::IPursuit* pursuit,
        native::IVehicle* vehicle
    );
    static void NFSMW_THISCALL HookSoundAiSyncPursuit(native::SoundAI* soundAi);
    static void NFSMW_THISCALL HookSoundAiUpdateVoiceActors(native::SoundAI* soundAi);
    static void NFSMW_THISCALL HookSoundAiUpdatePoliceVehicles(native::SoundAI* soundAi);
    static void NFSMW_THISCALL HookMusicFlowSetControl(native::MusicFlow* musicFlow, const void* message);
    static void NFSMW_THISCALL HookMusicFlowStopInteractive(native::MusicFlow* musicFlow);
    static void NFSMW_THISCALL HookMusicFlowStartLicensed(native::MusicFlow* musicFlow, std::uint32_t eventId);
    static void NFSMW_THISCALL HookEaxCopLostVisual(native::EAXCop* eaxCop);
    static void NFSMW_THISCALL HookMinimapTick(native::HudMinimap* self, void* player);
    static void NFSMW_THISCALL HookRacerBustedUpdateRanks(native::GRaceStatus* nativeStatus);
    static bool NFSMW_THISCALL HookBuildVehicleAudioSnapshot(
        mw05::ActiveVehicleAudioComponent* component,
        mw05::VehicleAudioSnapshot* snapshot
    );
    static void NFSMW_THISCALL HookInitializeCarSfxContainer(mw05::CARSFX_Container* self, std::uint32_t componentMask);
    static void NFSMW_THISCALL HookCarSfxSirenBind(mw05::CARSFX_Siren* self, mw05::CARSFX_Container* owner);
    static void NFSMW_THISCALL HookStartCopPursuit(
        native::IPursuitAI* self,
        native::AITarget* requestedTarget,
        native::ISimable* requestedSimable
    );
    static void NFSMW_CDECL HookScriptSpawnCop(
        void* requestedElement,
        const char* vehicleName,
        bool inPursuit,
        bool roadBlock
    );
    static bool IsCameraBarrierFilterEnabled();
    static void NFSMW_CDECL HookKnockoutRacer(native::ISimable* racerSimable);
    static int NFSMW_CDECL HookNotifyRaceFinished(native::ISimable* racerSimable);
    static void NFSMW_THISCALL HookRacerDriveTaskUpdate(void* task, float dt);
    static void NFSMW_THISCALL HookVehicleForceStopOff(native::IVehicle* vehicle, std::uint32_t flags);
    static bool NFSMW_THISCALL HookMinimapRacerIsActive(native::IVehicle* vehicle);
    static void NFSMW_THISCALL HookMinimapUpdatePolice(native::HudMinimap* minimap, native::IVehicle* vehicle);
    bool InstallFinalAudioSnapshotHook();
    bool InstallCarSfxSirenBindHook();
    bool InstallCarSfxContainerRecorderHook();
    void LoadConfiguration();
    void ApplyConfiguration(const Settings& settings);
    bool ValidateRacerHeatCapability();
    static hooks::GameHookCallbacks CreateHookCallbacks();
    static bool PrepareInterfaces();
    static void OnMusicStopOriginalReady();

    SPoliceConfiguration m_config;
    SPoliceHookState m_hooks;
    hooks::GameHookInstaller m_hookInstaller{m_hooks, CreateHookCallbacks(), &NFSLogDebug};
};
} // namespace cpa::runtime
