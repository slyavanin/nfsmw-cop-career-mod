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
    native::Attrib::Gen::pursuitlevels*(NFSMW_THISCALL*HookContingentProfile)(void* pursuitPrimary) = nullptr;
    bool (NFSMW_THISCALL*HookContingentUsesHeatBudget)(native::IPursuit* pursuit) = nullptr;
    PursuitCopRequestFn HookPursuitCopRequest = nullptr;
    PlacePursuitCopFn HookPlacePursuitCop = nullptr;
    PlaceRoadblockFn HookPlaceRoadblock = nullptr;
    VehicleSpawningEnabledFn HookVehicleSpawningEnabled = nullptr;
    KeepRoadblockCarFn KeepRoadblockCar = nullptr;
    bool (NFSMW_THISCALL*HookBuildVehicleAudioSnapshot)(
        mw05::ActiveVehicleAudioComponent* component,
        mw05::VehicleAudioSnapshot* snapshot
    ) = nullptr;
    void (NFSMW_FASTCALL*HookCarSelectNotify)(
        void* self,
        void*,
        std::uint32_t message,
        void* object,
        std::uint32_t param1,
        std::uint32_t param2
    ) = nullptr;
    void (NFSMW_THISCALL*HookCarSelectRefresh)(void* self) = nullptr;
    void (NFSMW_THISCALL*HookCarSfxSirenBind)(mw05::CARSFX_Siren* self, mw05::CARSFX_Container* owner) = nullptr;
    void (NFSMW_THISCALL*HookCopManagerUpdate)(native::AICopManager* manager) = nullptr;
    void (NFSMW_THISCALL*HookEaxCopLostVisual)(native::EAXCop* eaxCop) = nullptr;
    bool (NFSMW_FASTCALL*HookFEPackageStartup)(void* package, void*, void* gameInterface) = nullptr;
    void*(NFSMW_THISCALL*HookFindInterface)(void* interfaceList, void* handle) = nullptr;
    void*(NFSMW_FASTCALL*HookHudPackageLoad)(void* manager, void*, const char* packageName, std::uint32_t category) =
    nullptr;
    void (NFSMW_THISCALL*HookHudTick)(native::HudWidgetArray* self, std::uint32_t argument1, std::uint32_t argument2) =
    nullptr;
    void (NFSMW_THISCALL*HookInitializeCarSfxContainer)(mw05::CARSFX_Container* self, std::uint32_t componentMask) =
    nullptr;
    void (NFSMW_CDECL*HookKnockoutRacer)(native::ISimable* racerSimable) = nullptr;
    bool (NFSMW_THISCALL*HookMinimapRacerIsActive)(native::IVehicle* vehicle) = nullptr;
    void (NFSMW_THISCALL*HookMinimapTick)(native::HudMinimap* self, void* player) = nullptr;
    void (NFSMW_THISCALL*HookMinimapUpdatePolice)(native::HudMinimap* minimap, native::IVehicle* vehicle) = nullptr;
    void (NFSMW_THISCALL*HookMusicFlowSetControl)(native::MusicFlow* musicFlow, const void* message) = nullptr;
    void (NFSMW_THISCALL*HookMusicFlowStartLicensed)(native::MusicFlow* musicFlow, std::uint32_t eventId) = nullptr;
    void (NFSMW_THISCALL*HookMusicFlowStopInteractive)(native::MusicFlow* musicFlow) = nullptr;
    int (NFSMW_CDECL*HookNotifyRaceFinished)(native::ISimable* racerSimable) = nullptr;
    int (NFSMW_THISCALL*HookPursuitSupportRequest)(native::IPursuit* pursuit) = nullptr;
    void (NFSMW_THISCALL*HookRacerBustedUpdateRanks)(native::GRaceStatus* nativeStatus) = nullptr;
    void (NFSMW_THISCALL*HookRacerDriveTaskUpdate)(void* task, float dt) = nullptr;
    void (NFSMW_CDECL*HookScriptSpawnCop)(
        void* requestedElement,
        const char* vehicleName,
        bool inPursuit,
        bool roadBlock
    ) = nullptr;
    void (NFSMW_THISCALL*HookStartCopPursuit)(
        native::IPursuitAI* self,
        native::AITarget* requestedTarget,
        native::ISimable* requestedSimable
    ) = nullptr;
    void (NFSMW_CDECL*HookSetSoundControlFlag)(int enabled, int flagIndex, int source) = nullptr;
    void (NFSMW_THISCALL*HookSoundAiSyncPursuit)(native::SoundAI* soundAi) = nullptr;
    void (NFSMW_THISCALL*HookSoundAiUpdatePoliceVehicles)(native::SoundAI* soundAi) = nullptr;
    void (NFSMW_THISCALL*HookSoundAiUpdateVoiceActors)(native::SoundAI* soundAi) = nullptr;
    void (NFSMW_THISCALL*HookVehicleForceStopOff)(native::IVehicle* vehicle, std::uint32_t flags) = nullptr;
    void (NFSMW_CDECL*RegisterPolicePlayerWithNewPursuitTask)(
        native::IPursuit* pursuitTask,
        std::uint32_t nativeAddResult
    ) = nullptr;
    bool (*PrepareInterfaces)() = nullptr;
    void (*OnMusicStopOriginalReady)() = nullptr;
};
} // namespace cpa::hooks
