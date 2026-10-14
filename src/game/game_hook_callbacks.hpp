#pragma once
#include "platform/mw05/types.hpp"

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
    native::Attrib::Gen::pursuitlevels*(CPA_THISCALL*HookContingentProfile)(void* pursuitPrimary) = nullptr;
    bool (CPA_THISCALL*HookContingentUsesHeatBudget)(native::IPursuit* pursuit) = nullptr;
    PursuitCopRequestFn HookPursuitCopRequest = nullptr;
    PlacePursuitCopFn HookPlacePursuitCop = nullptr;
    PlaceRoadblockFn HookPlaceRoadblock = nullptr;
    VehicleSpawningEnabledFn HookVehicleSpawningEnabled = nullptr;
    KeepRoadblockCarFn KeepRoadblockCar = nullptr;
    bool (CPA_THISCALL*HookBuildVehicleAudioSnapshot)(
        game::ActiveVehicleAudioComponent* component,
        game::VehicleAudioSnapshot* snapshot
    ) = nullptr;
    void (CPA_FASTCALL*HookCarSelectNotify)(
        void* self,
        void*,
        std::uint32_t message,
        void* object,
        std::uint32_t param1,
        std::uint32_t param2
    ) = nullptr;
    void (CPA_THISCALL*HookCarSelectRefresh)(void* self) = nullptr;
    void (CPA_THISCALL*HookCarSfxSirenBind)(game::CARSFX_Siren* self, game::CARSFX_Container* owner) = nullptr;
    void (CPA_THISCALL*HookCopManagerUpdate)(native::AICopManager* manager) = nullptr;
    void (CPA_THISCALL*HookEaxCopLostVisual)(native::EAXCop* eaxCop) = nullptr;
    bool (CPA_FASTCALL*HookFEPackageStartup)(void* package, void*, void* gameInterface) = nullptr;
    void*(CPA_THISCALL*HookFindInterface)(void* interfaceList, void* handle) = nullptr;
    void*(CPA_FASTCALL*HookHudPackageLoad)(void* manager, void*, const char* packageName, std::uint32_t category) =
    nullptr;
    void (CPA_THISCALL*HookHudTick)(native::HudWidgetArray* self, std::uint32_t argument1, std::uint32_t argument2) =
    nullptr;
    void (CPA_THISCALL*HookInitializeCarSfxContainer)(game::CARSFX_Container* self, std::uint32_t componentMask) =
    nullptr;
    void (CPA_CDECL*HookKnockoutRacer)(native::ISimable* racerSimable) = nullptr;
    bool (CPA_THISCALL*HookMinimapRacerIsActive)(native::IVehicle* vehicle) = nullptr;
    void (CPA_THISCALL*HookMinimapTick)(native::HudMinimap* self, void* player) = nullptr;
    void (CPA_THISCALL*HookMinimapUpdatePolice)(native::HudMinimap* minimap, native::IVehicle* vehicle) = nullptr;
    void (CPA_THISCALL*HookMusicFlowSetControl)(native::MusicFlow* musicFlow, const void* message) = nullptr;
    void (CPA_THISCALL*HookMusicFlowStartLicensed)(native::MusicFlow* musicFlow, std::uint32_t eventId) = nullptr;
    void (CPA_THISCALL*HookMusicFlowStopInteractive)(native::MusicFlow* musicFlow) = nullptr;
    int (CPA_CDECL*HookNotifyRaceFinished)(native::ISimable* racerSimable) = nullptr;
    int (CPA_THISCALL*HookPursuitSupportRequest)(native::IPursuit* pursuit) = nullptr;
    void (CPA_THISCALL*HookRacerBustedUpdateRanks)(native::GRaceStatus* nativeStatus) = nullptr;
    void (CPA_THISCALL*HookRacerDriveTaskUpdate)(void* task, float dt) = nullptr;
    void (CPA_CDECL*HookScriptSpawnCop)(
        void* requestedElement,
        const char* vehicleName,
        bool inPursuit,
        bool roadBlock
    ) = nullptr;
    void (CPA_THISCALL*HookStartCopPursuit)(
        native::IPursuitAI* self,
        native::AITarget* requestedTarget,
        native::ISimable* requestedSimable
    ) = nullptr;
    void (CPA_CDECL*HookSetSoundControlFlag)(int enabled, int flagIndex, int source) = nullptr;
    void (CPA_THISCALL*HookSoundAiSyncPursuit)(native::SoundAI* soundAi) = nullptr;
    void (CPA_THISCALL*HookSoundAiUpdatePoliceVehicles)(native::SoundAI* soundAi) = nullptr;
    void (CPA_THISCALL*HookSoundAiUpdateVoiceActors)(native::SoundAI* soundAi) = nullptr;
    void (CPA_THISCALL*HookVehicleForceStopOff)(native::IVehicle* vehicle, std::uint32_t flags) = nullptr;
    void (CPA_CDECL*RegisterPolicePlayerWithNewPursuitTask)(
        native::IPursuit* pursuitTask,
        std::uint32_t nativeAddResult
    ) = nullptr;
    bool (*PrepareInterfaces)() = nullptr;
    void (*OnMusicStopOriginalReady)() = nullptr;
};
} // namespace cpa::hooks
