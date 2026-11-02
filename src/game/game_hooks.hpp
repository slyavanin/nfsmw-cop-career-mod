#pragma once
#include "core/vector3.hpp"

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Pursuit/PursuitAI.h>

#include <windows.h>

#include <cstdint>

#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa
{
}

namespace cpa::hooks
{
using VehicleForceStopOffFn = void(NFSMOD_THISCALL*)(native::IVehicle*, std::uint32_t);

using StartCopPursuitFn = nfs::IPursuitAI::StartPursuitFunction;
using GetInterfaceHandleFn = void*(NFSMOD_CDECL*)();
using FindInterfaceFn = void*(NFSMOD_THISCALL*)(void*, void*);
using KnockoutRacerFn = void(NFSMOD_CDECL*)(native::ISimable*);
using NotifyRaceFinishedFn = int(NFSMOD_CDECL*)(native::ISimable*);
using HudTickFn = void(NFSMOD_THISCALL*)(native::HudWidgetArray*, std::uint32_t, std::uint32_t);
using FEngLoadPackageFn = void*(NFSMOD_THISCALL*)(void*, const char*, std::uint32_t);
using FEPackageStartupFn = bool(NFSMOD_THISCALL*)(void*, void*);
using CarSelectRefreshFn = void(NFSMOD_THISCALL*)(void*);
using CarSelectNotifyFn = void(NFSMOD_THISCALL*)(void*, std::uint32_t, void*, std::uint32_t, std::uint32_t);
using MinimapTickFn = void(NFSMOD_THISCALL*)(native::HudMinimap*, void*);
using BuildVehicleAudioSnapshotFn = bool(NFSMOD_THISCALL*)(
    mw05::ActiveVehicleAudioComponent*,
    mw05::VehicleAudioSnapshot*
);
using CarSfxBindFn = void(NFSMOD_THISCALL*)(void*, void*);
using CreateCarSfxSirenFn = void*(NFSMOD_CDECL*)(int);
using InitializeCarSfxContainerFn = void(NFSMOD_THISCALL*)(void*, std::uint32_t);
using AssignDefaultCarSfxMixersFn = void(NFSMOD_THISCALL*)(void*);
using SetSoundControlFlagFn = void(NFSMOD_CDECL*)(int, int, int);
using SetUiObjectColorFn = void(NFSMOD_CDECL*)(void*, std::uint32_t);
using GenericMessageFn = void(NFSMOD_THISCALL*)(
    void*,
    const char*,
    bool,
    std::uint32_t,
    std::uint32_t,
    std::uint32_t,
    std::uint32_t
);
using ScriptSpawnCopFn = void(NFSMOD_CDECL*)(void*, const char*, bool, bool);
using CopManagerUpdateFn = void(NFSMOD_THISCALL*)(native::AICopManager*);
using PursuitCopRequestFn = const char*(NFSMOD_THISCALL*)(native::IPursuit*);
using PlacePursuitCopFn = bool(NFSMOD_THISCALL*)(native::AICopManager*, native::IPursuit*, native::IVehicle*);
using PursuitSupportRequestFn = int(NFSMOD_THISCALL*)(native::IPursuit*);
using PlaceRoadblockFn = bool(NFSMOD_THISCALL*)(native::AICopManager*, native::IPursuit*, int, const void*, const void*);
using VehicleSpawningEnabledFn = bool(NFSMOD_THISCALL*)(void*, bool);
using KeepRoadblockCarFn = bool(NFSMOD_CDECL*)(native::AICopManager*, native::IVehicle*);
using SoundAiSyncPursuitFn = void(NFSMOD_THISCALL*)(native::SoundAI*);
using SoundAiUpdatePoliceVehiclesFn = void(NFSMOD_THISCALL*)(native::SoundAI*);
using MusicFlowSetControlFn = void(NFSMOD_THISCALL*)(native::MusicFlow*, const void*);
using MusicFlowStopInteractiveFn = void(NFSMOD_THISCALL*)(native::MusicFlow*);
using MusicFlowStartLicensedFn = void(NFSMOD_THISCALL*)(native::MusicFlow*, std::uint32_t);
using EaxCopLostVisualFn = void(NFSMOD_THISCALL*)(native::EAXCop*);
using CopSpawnServiceResetFn = void(NFSMOD_THISCALL*)(void*, bool);
using CopSpawnServiceEnqueueFn = void(NFSMOD_THISCALL*)(void*, const Vector3*, const Vector3*, const char*, bool, bool);
} // namespace cpa::hooks
