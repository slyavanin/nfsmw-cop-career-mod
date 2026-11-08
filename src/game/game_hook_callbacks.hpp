#pragma once
#include "platform/sdk.hpp"

namespace game
{
class CARSFX_Container;
class CARSFX_Siren;
} // namespace game


#include "game/game_hooks.hpp"

namespace cpa::hooks
{
// Native entry points supplied by the application. The installer owns no
// gameplay objects and never decides what a police pursuit should do.
struct GameHookCallbacks final
{
    native::Attrib::Gen::pursuitlevels*(NFSMOD_THISCALL*HookContingentProfile)(void* pursuitPrimary) = nullptr;
    bool (NFSMOD_THISCALL*HookContingentUsesHeatBudget)(native::IPursuit* pursuit) = nullptr;
    PursuitCopRequestFn HookPursuitCopRequest = nullptr;
    PlacePursuitCopFn HookPlacePursuitCop = nullptr;
    PlaceRoadblockFn HookPlaceRoadblock = nullptr;
    VehicleSpawningEnabledFn HookVehicleSpawningEnabled = nullptr;
    KeepRoadblockCarFn KeepRoadblockCar = nullptr;
    bool (NFSMOD_THISCALL*HookBuildVehicleAudioSnapshot)(
        mw05::ActiveVehicleAudioComponent* component,
        mw05::VehicleAudioSnapshot* snapshot
    ) = nullptr;
    void (NFSMOD_FASTCALL*HookCarSelectNotify)(
        void* self,
        void*,
        std::uint32_t message,
        void* object,
        std::uint32_t param1,
        std::uint32_t param2
    ) = nullptr;
    void (NFSMOD_THISCALL*HookCarSelectRefresh)(void* self) = nullptr;
    void (NFSMOD_THISCALL*HookCarSfxSirenBind)(mw05::CARSFX_Siren* self, mw05::CARSFX_Container* owner) = nullptr;
    void (NFSMOD_THISCALL*HookCopManagerUpdate)(native::AICopManager* manager) = nullptr;
    void (NFSMOD_THISCALL*HookEaxCopLostVisual)(native::EAXCop* eaxCop) = nullptr;
    bool (NFSMOD_FASTCALL*HookFEPackageStartup)(void* package, void*, void* gameInterface) = nullptr;
    void*(NFSMOD_THISCALL*HookFindInterface)(void* interfaceList, void* handle) = nullptr;
    void*(NFSMOD_FASTCALL*HookHudPackageLoad)(void* manager, void*, const char* packageName, std::uint32_t category) =
    nullptr;
    void (NFSMOD_THISCALL*HookHudTick)(native::HudWidgetArray* self, std::uint32_t argument1, std::uint32_t argument2) =
    nullptr;
    void (NFSMOD_THISCALL*HookInitializeCarSfxContainer)(mw05::CARSFX_Container* self, std::uint32_t componentMask) =
    nullptr;
    void (NFSMOD_CDECL*HookKnockoutRacer)(native::ISimable* racerSimable) = nullptr;
    bool (NFSMOD_THISCALL*HookMinimapRacerIsActive)(native::IVehicle* vehicle) = nullptr;
    void (NFSMOD_THISCALL*HookMinimapTick)(native::HudMinimap* self, void* player) = nullptr;
    void (NFSMOD_THISCALL*HookMinimapUpdatePolice)(native::HudMinimap* minimap, native::IVehicle* vehicle) = nullptr;
    void (NFSMOD_THISCALL*HookMusicFlowSetControl)(native::MusicFlow* musicFlow, const void* message) = nullptr;
    void (NFSMOD_THISCALL*HookMusicFlowStartLicensed)(native::MusicFlow* musicFlow, std::uint32_t eventId) = nullptr;
    void (NFSMOD_THISCALL*HookMusicFlowStopInteractive)(native::MusicFlow* musicFlow) = nullptr;
    int (NFSMOD_CDECL*HookNotifyRaceFinished)(native::ISimable* racerSimable) = nullptr;
    int (NFSMOD_THISCALL*HookPursuitSupportRequest)(native::IPursuit* pursuit) = nullptr;
    void (NFSMOD_THISCALL*HookRacerBustedUpdateRanks)(native::GRaceStatus* nativeStatus) = nullptr;
    void (NFSMOD_THISCALL*HookRacerDriveTaskUpdate)(void* task, float dt) = nullptr;
    void (NFSMOD_CDECL*HookScriptSpawnCop)(
        void* requestedElement,
        const char* vehicleName,
        bool inPursuit,
        bool roadBlock
    ) = nullptr;
    void (NFSMOD_THISCALL*HookStartCopPursuit)(
        native::IPursuitAI* self,
        native::AITarget* requestedTarget,
        native::ISimable* requestedSimable
    ) = nullptr;
    void (NFSMOD_CDECL*HookSetSoundControlFlag)(int enabled, int flagIndex, int source) = nullptr;
    void (NFSMOD_THISCALL*HookSoundAiSyncPursuit)(native::SoundAI* soundAi) = nullptr;
    void (NFSMOD_THISCALL*HookSoundAiUpdatePoliceVehicles)(native::SoundAI* soundAi) = nullptr;
    void (NFSMOD_THISCALL*HookSoundAiUpdateVoiceActors)(native::SoundAI* soundAi) = nullptr;
    void (NFSMOD_THISCALL*HookVehicleForceStopOff)(native::IVehicle* vehicle, std::uint32_t flags) = nullptr;
    void (NFSMOD_CDECL*RegisterPolicePlayerWithNewPursuitTask)(
        native::IPursuit* pursuitTask,
        std::uint32_t nativeAddResult
    ) = nullptr;
    bool (*PrepareInterfaces)() = nullptr;
    void (*OnMusicStopOriginalReady)() = nullptr;
};
} // namespace cpa::hooks
