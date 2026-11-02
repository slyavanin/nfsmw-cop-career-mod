#pragma once
#include "platform/mw05/types.hpp"

namespace game
{
class CARSFX_Container;
class CARSFX_Siren;
} // namespace game

#include "platform/game_memory.hpp"
#include "platform/code_patch.hpp"
#include "platform/logger.hpp"
#include "game/settings.hpp"

#include "platform/calling_conventions.hpp"
#include "game/game_hook_installer.hpp"
#include "game/police_hook_state.hpp"
#include "platform/mw05/native.hpp"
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
    static void CPA_CDECL HookSetSoundControlFlag(int enabled, int flagIndex, int source);
    static void CPA_THISCALL HookHudTick(
        native::HudWidgetArray* self,
        std::uint32_t argument1,
        std::uint32_t argument2
    );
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
    static void CPA_CDECL RegisterPolicePlayerWithNewPursuitTask(
        native::IPursuit* pursuitTask,
        std::uint32_t nativeAddResult
    );
    static void CPA_THISCALL HookCopManagerUpdate(native::AICopManager* manager);
    static int CPA_THISCALL HookPursuitSupportRequest(native::IPursuit* pursuit);
    static bool CPA_THISCALL HookPlaceRoadblock(
        native::AICopManager* manager, native::IPursuit* pursuit, int request,
        const void* position, const void* placementContext);
    static bool CPA_THISCALL HookVehicleSpawningEnabled(void* service, bool isDespawn);
    static bool CPA_CDECL KeepRoadblockCar(native::AICopManager* manager, native::IVehicle* vehicle);
    static native::Attrib::Gen::pursuitlevels* CPA_THISCALL HookContingentProfile(void* pursuitPrimary);
    static bool CPA_THISCALL HookContingentUsesHeatBudget(native::IPursuit* pursuit);
    static const char* CPA_THISCALL HookPursuitCopRequest(native::IPursuit* pursuit);
    static bool CPA_THISCALL HookPlacePursuitCop(
        native::AICopManager* manager,
        native::IPursuit* pursuit,
        native::IVehicle* vehicle
    );
    static void CPA_THISCALL HookSoundAiSyncPursuit(native::SoundAI* soundAi);
    static void CPA_THISCALL HookSoundAiUpdateVoiceActors(native::SoundAI* soundAi);
    static void CPA_THISCALL HookSoundAiUpdatePoliceVehicles(native::SoundAI* soundAi);
    static void CPA_THISCALL HookMusicFlowSetControl(native::MusicFlow* musicFlow, const void* message);
    static void CPA_THISCALL HookMusicFlowStopInteractive(native::MusicFlow* musicFlow);
    static void CPA_THISCALL HookMusicFlowStartLicensed(native::MusicFlow* musicFlow, std::uint32_t eventId);
    static void CPA_THISCALL HookEaxCopLostVisual(native::EAXCop* eaxCop);
    static void CPA_THISCALL HookMinimapTick(native::HudMinimap* self, void* player);
    static void CPA_THISCALL HookRacerBustedUpdateRanks(native::GRaceStatus* nativeStatus);
    static bool CPA_THISCALL HookBuildVehicleAudioSnapshot(
        game::ActiveVehicleAudioComponent* component,
        game::VehicleAudioSnapshot* snapshot
    );
    static void CPA_THISCALL HookInitializeCarSfxContainer(game::CARSFX_Container* self, std::uint32_t componentMask);
    static void CPA_THISCALL HookCarSfxSirenBind(game::CARSFX_Siren* self, game::CARSFX_Container* owner);
    static void CPA_THISCALL HookStartCopPursuit(
        native::IPursuitAI* self,
        native::AITarget* requestedTarget,
        native::ISimable* requestedSimable
    );
    static void CPA_CDECL HookScriptSpawnCop(
        void* requestedElement,
        const char* vehicleName,
        bool inPursuit,
        bool roadBlock
    );
    static bool IsCameraBarrierFilterEnabled();
    static void CPA_CDECL HookKnockoutRacer(native::ISimable* racerSimable);
    static int CPA_CDECL HookNotifyRaceFinished(native::ISimable* racerSimable);
    static void CPA_THISCALL HookRacerDriveTaskUpdate(void* task, float dt);
    static void CPA_THISCALL HookVehicleForceStopOff(native::IVehicle* vehicle, std::uint32_t flags);
    static bool CPA_THISCALL HookMinimapRacerIsActive(native::IVehicle* vehicle);
    static void CPA_THISCALL HookMinimapUpdatePolice(native::HudMinimap* minimap, native::IVehicle* vehicle);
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
