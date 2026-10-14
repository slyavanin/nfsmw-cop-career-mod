#pragma once

#include "platform/mw05/types.hpp"
#include "pursuit/pursuit_ai.hpp"

#include <windows.h>

#include <cstdint>

#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa
{
struct Vector3;
}

namespace cpa::hooks
{
using VehicleForceStopOffFn = void(CPA_THISCALL*)(native::IVehicle*, std::uint32_t);

using StartCopPursuitFn = nfs::IPursuitAIView::StartPursuitFunction;
using GetInterfaceHandleFn = void*(CPA_CDECL*)();
using FindInterfaceFn = void*(CPA_THISCALL*)(void*, void*);
using KnockoutRacerFn = void(CPA_CDECL*)(native::ISimable*);
using NotifyRaceFinishedFn = int(CPA_CDECL*)(native::ISimable*);
using HudTickFn = void(CPA_THISCALL*)(native::HudWidgetArray*, std::uint32_t, std::uint32_t);
using FEngLoadPackageFn = void*(CPA_THISCALL*)(void*, const char*, std::uint32_t);
using FEPackageStartupFn = bool(CPA_THISCALL*)(void*, void*);
using CarSelectRefreshFn = void(CPA_THISCALL*)(void*);
using CarSelectNotifyFn = void(CPA_THISCALL*)(void*, std::uint32_t, void*, std::uint32_t, std::uint32_t);
using MinimapTickFn = void(CPA_THISCALL*)(native::HudMinimap*, void*);
using BuildVehicleAudioSnapshotFn = bool(CPA_THISCALL*)(
    game::ActiveVehicleAudioComponent*,
    game::VehicleAudioSnapshot*
);
using CarSfxBindFn = void(CPA_THISCALL*)(void*, void*);
using CreateCarSfxSirenFn = void*(CPA_CDECL*)(int);
using InitializeCarSfxContainerFn = void(CPA_THISCALL*)(void*, std::uint32_t);
using AssignDefaultCarSfxMixersFn = void(CPA_THISCALL*)(void*);
using SetSoundControlFlagFn = void(CPA_CDECL*)(int, int, int);
using SetUiObjectColorFn = void(CPA_CDECL*)(void*, std::uint32_t);
using GenericMessageFn = void(CPA_THISCALL*)(
    void*,
    const char*,
    bool,
    std::uint32_t,
    std::uint32_t,
    std::uint32_t,
    std::uint32_t
);
using ScriptSpawnCopFn = void(CPA_CDECL*)(void*, const char*, bool, bool);
using CopManagerUpdateFn = void(CPA_THISCALL*)(native::AICopManager*);
using PursuitCopRequestFn = const char*(CPA_THISCALL*)(native::IPursuit*);
using PlacePursuitCopFn = bool(CPA_THISCALL*)(native::AICopManager*, native::IPursuit*, native::IVehicle*);
using PursuitSupportRequestFn = int(CPA_THISCALL*)(native::IPursuit*);
using PlaceRoadblockFn = bool(CPA_THISCALL*)(native::AICopManager*, native::IPursuit*, int, const void*, const void*);
using VehicleSpawningEnabledFn = bool(CPA_THISCALL*)(void*, bool);
using KeepRoadblockCarFn = bool(CPA_CDECL*)(native::AICopManager*, native::IVehicle*);
using SoundAiSyncPursuitFn = void(CPA_THISCALL*)(native::SoundAI*);
using SoundAiUpdatePoliceVehiclesFn = void(CPA_THISCALL*)(native::SoundAI*);
using MusicFlowSetControlFn = void(CPA_THISCALL*)(native::MusicFlow*, const void*);
using MusicFlowStopInteractiveFn = void(CPA_THISCALL*)(native::MusicFlow*);
using MusicFlowStartLicensedFn = void(CPA_THISCALL*)(native::MusicFlow*, std::uint32_t);
using EaxCopLostVisualFn = void(CPA_THISCALL*)(native::EAXCop*);
using CopSpawnServiceResetFn = void(CPA_THISCALL*)(void*, bool);
using CopSpawnServiceEnqueueFn = void(CPA_THISCALL*)(void*, const Vector3*, const Vector3*, const char*, bool, bool);
} // namespace cpa::hooks
