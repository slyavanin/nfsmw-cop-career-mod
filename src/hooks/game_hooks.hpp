#pragma once

#include <windows.h>

#include <cstdint>

#include "core/calling_conventions.hpp"
#include "nfs/game_memory.hpp"

namespace cpa { struct Vector3; }

namespace cpa::hooks {

using VehicleForceStopOffFn = void(CPA_THISCALL*)(void*, std::uint32_t);

using SetCopGoalFn = void(CPA_THISCALL*)(void*, void*, void*);
using TargetFn = void(CPA_THISCALL*)(void*, void*);
using ClearTargetFn = void(CPA_THISCALL*)(void*);
using GetInterfaceHandleFn = void*(CPA_CDECL*)();
using FindInterfaceFn = void*(CPA_THISCALL*)(void*, void*);
using GetGameElementFn = void*(CPA_CDECL*)(int);
using GetRaceTypeFn = int(CPA_THISCALL*)(void*);
using KnockoutRacerFn = void(CPA_CDECL*)(void*);
using NotifyRaceFinishedFn = int(CPA_CDECL*)(void*);
using HudTickFn =
    void(CPA_THISCALL*)(void*, std::uint32_t, std::uint32_t);
using FEngLoadPackageFn =
    void*(CPA_THISCALL*)(
        void*, const char*, std::uint32_t);
using FEPackageStartupFn =
    bool(CPA_THISCALL*)(void*, void*);
using CarSelectRefreshFn =
    void(CPA_THISCALL*)(void*);
using CarSelectNotifyFn =
    void(CPA_THISCALL*)(
        void*, std::uint32_t, void*,
        std::uint32_t, std::uint32_t);
using MinimapTickFn = void(CPA_THISCALL*)(void*, void*);
using BuildVehicleAudioSnapshotFn =
    bool(CPA_THISCALL*)(
        game::ActiveVehicleAudioComponent*,
        game::VehicleAudioSnapshot*);
using CarSfxBindFn = void(CPA_THISCALL*)(void*, void*);
using CreateCarSfxSirenFn = void*(CPA_CDECL*)(int);
using InitializeCarSfxContainerFn =
    void(CPA_THISCALL*)(void*, std::uint32_t);
using AssignDefaultCarSfxMixersFn =
    void(CPA_THISCALL*)(void*);
using SetSoundControlFlagFn = void(CPA_CDECL*)(int, int, int);
using SetUiObjectColorFn =
    void(CPA_CDECL*)(void*, std::uint32_t);
using GenericMessageFn =
    void(CPA_THISCALL*)(
        void*, const char*, bool, std::uint32_t, std::uint32_t,
        std::uint32_t, std::uint32_t);
using ScriptSpawnCopFn =
    void(CPA_CDECL*)(void*, const char*, bool, bool);
using ConstructAiTargetFn =
    void*(CPA_THISCALL*)(void*, void*);
using CopManagerUpdateFn = void(CPA_THISCALL*)(void*);
using PursuitSupportRequestFn = int(CPA_THISCALL*)(void*);
using PursuitShouldTerminateFn =
    bool(CPA_THISCALL*)(void*);
using SoundAiSyncPursuitFn =
    void(CPA_THISCALL*)(void*);
using SoundAiUpdatePoliceVehiclesFn =
    void(CPA_THISCALL*)(void*);
using MusicFlowSetControlFn =
    void(CPA_THISCALL*)(void*, const void*);
using MusicFlowStopInteractiveFn =
    void(CPA_THISCALL*)(void*);
using MusicFlowStartLicensedFn =
    void(CPA_THISCALL*)(void*, std::uint32_t);
using EaxCopLostVisualFn =
    void(CPA_THISCALL*)(void*);
using CopSpawnServiceResetFn =
    void(CPA_THISCALL*)(void*, bool);
using CopSpawnServiceEnqueueFn =
    void(CPA_THISCALL*)(
        void*, const cpa::Vector3*, const cpa::Vector3*,
        const char*, bool, bool);

}  // namespace cpa::hooks
