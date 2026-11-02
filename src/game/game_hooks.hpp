#pragma once
#include "core/vector3.hpp"

#include "platform/sdk.hpp"
#include "pursuit/pursuit_ai.hpp"

#include <windows.h>

#include <cstdint>

#include <NFSMWSDK/Game.MW05/MW05.h>

namespace cpa
{
}

namespace cpa::hooks
{
using VehicleForceStopOffFn = void(NFSMW_THISCALL*)(native::IVehicle*, std::uint32_t);

using StartCopPursuitFn = nfs::IPursuitAIView::StartPursuitFunction;
using GetInterfaceHandleFn = void*(NFSMW_CDECL*)();
using FindInterfaceFn = void*(NFSMW_THISCALL*)(void*, void*);
using KnockoutRacerFn = void(NFSMW_CDECL*)(native::ISimable*);
using NotifyRaceFinishedFn = int(NFSMW_CDECL*)(native::ISimable*);
using HudTickFn = void(NFSMW_THISCALL*)(native::HudWidgetArray*, std::uint32_t, std::uint32_t);
using FEngLoadPackageFn = void*(NFSMW_THISCALL*)(void*, const char*, std::uint32_t);
using FEPackageStartupFn = bool(NFSMW_THISCALL*)(void*, void*);
using CarSelectRefreshFn = void(NFSMW_THISCALL*)(void*);
using CarSelectNotifyFn = void(NFSMW_THISCALL*)(void*, std::uint32_t, void*, std::uint32_t, std::uint32_t);
using MinimapTickFn = void(NFSMW_THISCALL*)(native::HudMinimap*, void*);
using BuildVehicleAudioSnapshotFn = bool(NFSMW_THISCALL*)(
    mw05::ActiveVehicleAudioComponent*,
    mw05::VehicleAudioSnapshot*
);
using CarSfxBindFn = void(NFSMW_THISCALL*)(void*, void*);
using CreateCarSfxSirenFn = void*(NFSMW_CDECL*)(int);
using InitializeCarSfxContainerFn = void(NFSMW_THISCALL*)(void*, std::uint32_t);
using AssignDefaultCarSfxMixersFn = void(NFSMW_THISCALL*)(void*);
using SetSoundControlFlagFn = void(NFSMW_CDECL*)(int, int, int);
using SetUiObjectColorFn = void(NFSMW_CDECL*)(void*, std::uint32_t);
using GenericMessageFn = void(NFSMW_THISCALL*)(
    void*,
    const char*,
    bool,
    std::uint32_t,
    std::uint32_t,
    std::uint32_t,
    std::uint32_t
);
using ScriptSpawnCopFn = void(NFSMW_CDECL*)(void*, const char*, bool, bool);
using CopManagerUpdateFn = void(NFSMW_THISCALL*)(native::AICopManager*);
using PursuitCopRequestFn = const char*(NFSMW_THISCALL*)(native::IPursuit*);
using PlacePursuitCopFn = bool(NFSMW_THISCALL*)(native::AICopManager*, native::IPursuit*, native::IVehicle*);
using PursuitSupportRequestFn = int(NFSMW_THISCALL*)(native::IPursuit*);
using PlaceRoadblockFn = bool(NFSMW_THISCALL*)(native::AICopManager*, native::IPursuit*, int, const void*, const void*);
using VehicleSpawningEnabledFn = bool(NFSMW_THISCALL*)(void*, bool);
using KeepRoadblockCarFn = bool(NFSMW_CDECL*)(native::AICopManager*, native::IVehicle*);
using SoundAiSyncPursuitFn = void(NFSMW_THISCALL*)(native::SoundAI*);
using SoundAiUpdatePoliceVehiclesFn = void(NFSMW_THISCALL*)(native::SoundAI*);
using MusicFlowSetControlFn = void(NFSMW_THISCALL*)(native::MusicFlow*, const void*);
using MusicFlowStopInteractiveFn = void(NFSMW_THISCALL*)(native::MusicFlow*);
using MusicFlowStartLicensedFn = void(NFSMW_THISCALL*)(native::MusicFlow*, std::uint32_t);
using EaxCopLostVisualFn = void(NFSMW_THISCALL*)(native::EAXCop*);
using CopSpawnServiceResetFn = void(NFSMW_THISCALL*)(void*, bool);
using CopSpawnServiceEnqueueFn = void(NFSMW_THISCALL*)(void*, const Vector3*, const Vector3*, const char*, bool, bool);
} // namespace cpa::hooks
