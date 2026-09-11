#include "core/x86.hpp"
#include "hooks/game_hook_installer.hpp"

#include <cstring>

#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/executable_profile.hpp"

namespace cpa::hooks {
using namespace cpa::profile;

bool GameHookInstaller::InstallMusicFlowSetControlDetour() {
    if (m_hooks.m_bMusicFlowSetControlInstalled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(game::address::function::MusicFlowSetControl));
    if (!GameMemory::IsReadable(
            target,
            sizeof(kExpectedMusicFlowSetControlPrologue)) ||
        std::memcmp(
            target,
            kExpectedMusicFlowSetControlPrologue,
            sizeof(kExpectedMusicFlowSetControlPrologue)) != 0) {
        DebugWrite(
            "MusicFlow Control signature mismatch; pursuit stem arbitration disabled");
        return false;
    }

    // mov eax,[absolute] + test eax,eax. Stop before the relative JE so
    // the trampoline contains no relocated branch.
    constexpr std::size_t stolenSize = 7u;
    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + cpa::x86::RelativeBranchSize,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = cpa::x86::JumpRelative;
    const std::int32_t jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(
            trampoline + stolenSize + cpa::x86::RelativeBranchSize));
    std::memcpy(
        trampoline + stolenSize + 1u,
        &jumpBack, sizeof(jumpBack));
    m_hooks.m_pMusicFlowSetControlTrampoline = trampoline;
    m_hooks.m_pMusicFlowSetControl =
        reinterpret_cast<MusicFlowSetControlFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize,
            PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        m_hooks.m_pMusicFlowSetControl = nullptr;
        m_hooks.m_pMusicFlowSetControlTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = cpa::x86::JumpRelative;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(
            m_callbacks.HookMusicFlowSetControl) -
        reinterpret_cast<std::intptr_t>(target + cpa::x86::RelativeBranchSize));
    std::memcpy(
        target + 1u,
        &jumpToHook, sizeof(jumpToHook));
    for (std::size_t index = cpa::x86::RelativeBranchSize;
         index < stolenSize; ++index) {
        target[index] = cpa::x86::Nop;
    }
    DWORD ignored = 0;
    VirtualProtect(
        target, stolenSize,
        oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), target, stolenSize);

    m_hooks.m_bMusicFlowSetControlInstalled = true;
    DebugWrite(
        "MusicFlow Control arbitration hook installed");
    return true;
}

bool GameHookInstaller::InstallMusicFlowStopInteractiveDetour() {
    if (m_hooks.m_bMusicFlowStopInteractiveInstalled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::function::
                MusicFlowStopInteractive));
    constexpr std::size_t stolenSize =
        sizeof(kExpectedMusicFlowStopInteractivePrologue);
    if (!GameMemory::IsReadable(target, stolenSize) ||
        std::memcmp(
            target,
            kExpectedMusicFlowStopInteractivePrologue,
            stolenSize) != 0) {
        DebugWrite(
            "MusicFlow StopInteractive signature mismatch; pursuit score hold disabled");
        return false;
    }

    // push ebx; push esi; mov esi,ecx; mov eax,[esi+148h].  The copied
    // instructions have no relative operands and can execute unchanged in
    // the trampoline.
    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + cpa::x86::RelativeBranchSize,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = cpa::x86::JumpRelative;
    const std::int32_t jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(
            trampoline + stolenSize + cpa::x86::RelativeBranchSize));
    std::memcpy(
        trampoline + stolenSize + 1u,
        &jumpBack, sizeof(jumpBack));
    m_hooks.m_pMusicFlowStopInteractiveTrampoline = trampoline;
    m_hooks.m_pMusicFlowStopInteractive =
        reinterpret_cast<MusicFlowStopInteractiveFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize,
            PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        m_hooks.m_pMusicFlowStopInteractive = nullptr;
        m_hooks.m_pMusicFlowStopInteractiveTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = cpa::x86::JumpRelative;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(
            m_callbacks.HookMusicFlowStopInteractive) -
        reinterpret_cast<std::intptr_t>(target + cpa::x86::RelativeBranchSize));
    std::memcpy(
        target + 1u, &jumpToHook,
        sizeof(jumpToHook));
    for (std::size_t index = cpa::x86::RelativeBranchSize;
         index < stolenSize; ++index) {
        target[index] = cpa::x86::Nop;
    }
    DWORD ignored = 0;
    VirtualProtect(
        target, stolenSize,
        oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), target, stolenSize);

    m_hooks.m_bMusicFlowStopInteractiveInstalled = true;
    m_callbacks.OnMusicStopOriginalReady();
    DebugWrite(
        "MusicFlow active-pursuit StopInteractive guard installed");
    return true;
}

bool GameHookInstaller::InstallMusicFlowStartLicensedDetour() {
    if (m_hooks.m_bMusicFlowStartLicensedInstalled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::function::
                MusicFlowStartLicensed));
    constexpr std::size_t stolenSize =
        sizeof(kExpectedMusicFlowStartLicensedPrologue);
    if (!GameMemory::IsReadable(target, stolenSize) ||
        std::memcmp(
            target,
            kExpectedMusicFlowStartLicensedPrologue,
            stolenSize) != 0) {
        DebugWrite(
            "MusicFlow StartLicensed signature mismatch; licensed takeover guard disabled");
        return false;
    }

    // push esi; mov esi,ecx; mov eax,[esi+148h].  This is the complete
    // branch-free prologue preceding the mode-2 write.
    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + cpa::x86::RelativeBranchSize,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = cpa::x86::JumpRelative;
    const std::int32_t jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(
            trampoline + stolenSize + cpa::x86::RelativeBranchSize));
    std::memcpy(
        trampoline + stolenSize + 1u,
        &jumpBack, sizeof(jumpBack));
    m_hooks.m_pMusicFlowStartLicensedTrampoline = trampoline;
    m_hooks.m_pMusicFlowStartLicensed =
        reinterpret_cast<MusicFlowStartLicensedFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize,
            PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        m_hooks.m_pMusicFlowStartLicensed = nullptr;
        m_hooks.m_pMusicFlowStartLicensedTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = cpa::x86::JumpRelative;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(
            m_callbacks.HookMusicFlowStartLicensed) -
        reinterpret_cast<std::intptr_t>(target + cpa::x86::RelativeBranchSize));
    std::memcpy(
        target + 1u, &jumpToHook,
        sizeof(jumpToHook));
    for (std::size_t index = cpa::x86::RelativeBranchSize;
         index < stolenSize; ++index) {
        target[index] = cpa::x86::Nop;
    }
    DWORD ignored = 0;
    VirtualProtect(
        target, stolenSize,
        oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), target, stolenSize);

    m_hooks.m_bMusicFlowStartLicensedInstalled = true;
    DebugWrite(
        "MusicFlow active-pursuit StartLicensed guard installed");
    return true;
}

bool GameHookInstaller::InstallEaxCopLostVisualHook() {
    if (m_hooks.m_bEaxCopLostVisualInstalled) return true;
    auto** table = reinterpret_cast<void**>(
        GameMemory::Rebase(game::address::vtable::EaxCop));
    void** slot = table + game::slot::EaxCopLostVisual;
    void* expected = reinterpret_cast<void*>(
        GameMemory::Rebase(game::address::function::EaxCopLostVisual));
    if (!GameMemory::IsReadable(slot, sizeof(*slot)) ||
        *slot != expected ||
        !GameMemory::IsReadable(
            expected,
            sizeof(kExpectedEaxCopLostVisualPrologue)) ||
        std::memcmp(
            expected,
            kExpectedEaxCopLostVisualPrologue,
            sizeof(kExpectedEaxCopLostVisualPrologue)) != 0) {
        DebugWrite(
            "EAXCop LostVisual vtable mismatch; hand-off suppression disabled");
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            slot, sizeof(*slot),
            PAGE_READWRITE, &oldProtect)) {
        return false;
    }
    m_hooks.m_pEaxCopLostVisual =
        reinterpret_cast<EaxCopLostVisualFn>(*slot);
    *slot = reinterpret_cast<void*>(
        m_callbacks.HookEaxCopLostVisual);
    DWORD ignored = 0;
    VirtualProtect(
        slot, sizeof(*slot),
        oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), slot, sizeof(*slot));

    m_hooks.m_bEaxCopLostVisualInstalled = true;
    DebugWrite(
        "EAXCop LostVisual hand-off guard installed");
    return true;
}

bool GameHookInstaller::InstallSoundAiSyncPursuitHook() {
    if (m_hooks.m_bSoundAiSyncPursuitInstalled) return true;
    auto* call = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::callsite::
                SoundAiSyncPursuit));
    constexpr std::size_t callSize =
        sizeof(kExpectedSoundAiSyncPursuitCall);
    if (!GameMemory::IsReadable(call, callSize) ||
        std::memcmp(
            call,
            kExpectedSoundAiSyncPursuitCall,
            callSize) != 0) {
        DebugWrite(
            "SoundAI SyncPursuit call mismatch; "
            "native police radio disabled");
        return false;
    }

    m_hooks.m_pSoundAiSyncPursuit =
        reinterpret_cast<SoundAiSyncPursuitFn>(
            GameMemory::Rebase(
                game::address::function::
                    SoundAiSyncPursuit));
    if (!cpa::GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(
                m_hooks.m_pSoundAiSyncPursuit))) {
        m_hooks.m_pSoundAiSyncPursuit = nullptr;
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            call, callSize,
            PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        m_hooks.m_pSoundAiSyncPursuit = nullptr;
        return false;
    }
    const std::int32_t displacement =
        static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                m_callbacks.HookSoundAiSyncPursuit) -
            reinterpret_cast<std::intptr_t>(
                call + callSize));
    call[0] = cpa::x86::CallRelative;
    std::memcpy(
        call + 1, &displacement,
        sizeof(displacement));
    DWORD ignored = 0;
    VirtualProtect(
        call, callSize, oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), call, callSize);

    m_hooks.m_bSoundAiSyncPursuitInstalled = true;
    DebugWrite(
        "native SoundAI police-radio pursuit bridge installed");
    return true;
}

bool GameHookInstaller::InstallSoundAiUpdateVoiceActorsHook() {
    if (m_hooks.m_bSoundAiUpdateVoiceActorsInstalled) return true;
    auto* call = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::callsite::
                SoundAiUpdateVoiceActors));
    constexpr std::size_t callSize =
        sizeof(kExpectedSoundAiUpdateVoiceActorsCall);
    if (!GameMemory::IsReadable(call, callSize) ||
        std::memcmp(
            call,
            kExpectedSoundAiUpdateVoiceActorsCall,
            callSize) != 0) {
        DebugWrite(
            "SoundAI UpdateVoiceActors call mismatch; "
            "selected-offender context bridge disabled");
        return false;
    }

    m_hooks.m_pSoundAiUpdateVoiceActors =
        reinterpret_cast<SoundAiSyncPursuitFn>(
            GameMemory::Rebase(
                game::address::function::
                    SoundAiUpdateVoiceActors));
    if (!cpa::GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(
                m_hooks.m_pSoundAiUpdateVoiceActors))) {
        m_hooks.m_pSoundAiUpdateVoiceActors = nullptr;
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            call, callSize,
            PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        m_hooks.m_pSoundAiUpdateVoiceActors = nullptr;
        return false;
    }
    const std::int32_t displacement =
        static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                m_callbacks.HookSoundAiUpdateVoiceActors) -
            reinterpret_cast<std::intptr_t>(
                call + callSize));
    call[0] = cpa::x86::CallRelative;
    std::memcpy(
        call + 1, &displacement,
        sizeof(displacement));
    DWORD ignored = 0;
    VirtualProtect(
        call, callSize, oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), call, callSize);

    m_hooks.m_bSoundAiUpdateVoiceActorsInstalled = true;
    DebugWrite(
        "native SoundAI selected-offender speech context bridge installed");
    return true;
}

bool GameHookInstaller::InstallSoundAiUpdatePoliceVehiclesHook() {
    if (m_hooks.m_bSoundAiUpdatePoliceVehiclesInstalled) {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::function::
                SoundAiUpdatePoliceVehicles));
    constexpr std::size_t stolenSize =
        sizeof(kExpectedSoundAiUpdatePoliceVehiclesPrologue);
    if (!GameMemory::IsReadable(target, stolenSize) ||
        std::memcmp(
            target,
            kExpectedSoundAiUpdatePoliceVehiclesPrologue,
            stolenSize) != 0) {
        DebugWrite(
            "SoundAI police-observation signature mismatch; "
            "PlayerCar pursuit-music input disabled");
        return false;
    }

    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + cpa::x86::RelativeBranchSize,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = cpa::x86::JumpRelative;
    const std::int32_t jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(
            trampoline + stolenSize + cpa::x86::RelativeBranchSize));
    std::memcpy(
        trampoline + stolenSize + 1u,
        &jumpBack, sizeof(jumpBack));
    m_hooks.m_pSoundAiUpdatePoliceVehiclesTrampoline =
        trampoline;
    m_hooks.m_pSoundAiUpdatePoliceVehicles =
        reinterpret_cast<SoundAiUpdatePoliceVehiclesFn>(
            trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize,
            PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        m_hooks.m_pSoundAiUpdatePoliceVehicles = nullptr;
        m_hooks.m_pSoundAiUpdatePoliceVehiclesTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = cpa::x86::JumpRelative;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(
            m_callbacks.HookSoundAiUpdatePoliceVehicles) -
        reinterpret_cast<std::intptr_t>(target + cpa::x86::RelativeBranchSize));
    std::memcpy(
        target + 1u,
        &jumpToHook, sizeof(jumpToHook));
    for (std::size_t index = cpa::x86::RelativeBranchSize;
         index < stolenSize; ++index) {
        target[index] = cpa::x86::Nop;
    }
    DWORD ignored = 0;
    VirtualProtect(
        target, stolenSize,
        oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), target, stolenSize);

    m_hooks.m_bSoundAiUpdatePoliceVehiclesInstalled = true;
    DebugWrite(
        "PlayerCar added to native SoundAI police-observation aggregate");
    return true;
}

bool GameHookInstaller::InstallFinalAudioSnapshotHook() {
    if (m_hooks.m_bFinalAudioSnapshotInstalled) return true;

    auto* call = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(game::address::callsite::BuildVehicleAudioSnapshot));
    if (!GameMemory::IsReadable(call, sizeof(kExpectedBuildAudioSnapshotCall)) ||
        std::memcmp(
            call, kExpectedBuildAudioSnapshotCall,
            sizeof(kExpectedBuildAudioSnapshotCall)) != 0) {
        DebugWrite(
            "unsupported speed.exe: final audio snapshot call mismatch; "
            "player siren state hook disabled");
        return false;
    }

    m_hooks.m_pBuildVehicleAudioSnapshot =
        reinterpret_cast<BuildVehicleAudioSnapshotFn>(
            GameMemory::Rebase(
                game::address::function::BuildVehicleAudioSnapshot));

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            call, sizeof(kExpectedBuildAudioSnapshotCall),
            PAGE_EXECUTE_READWRITE, &oldProtect)) {
        DebugWrite("failed to make final audio snapshot call writable");
        return false;
    }
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(
            m_callbacks.HookBuildVehicleAudioSnapshot) -
        reinterpret_cast<std::intptr_t>(call + cpa::x86::RelativeBranchSize));
    call[0] = cpa::x86::CallRelative;
    std::memcpy(call + 1, &jumpToHook, sizeof(jumpToHook));
    DWORD ignored = 0;
    VirtualProtect(
        call, sizeof(kExpectedBuildAudioSnapshotCall),
        oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), call,
        sizeof(kExpectedBuildAudioSnapshotCall));

    m_hooks.m_bFinalAudioSnapshotInstalled = true;
    DebugWrite("final player siren audio snapshot hook installed");
    return true;
}

bool GameHookInstaller::InstallSoundControlFlagHook() {
    if (m_hooks.m_bSoundControlFlagInstalled) return true;
    // Also owns HUD visibility on pause, including with sirens disabled.

    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(game::address::function::SetSoundControlFlag));
    if (!GameMemory::IsReadable(
            target,
            sizeof(kExpectedSetSoundControlFlagPrologue)) ||
        std::memcmp(
            target, kExpectedSetSoundControlFlagPrologue,
            sizeof(kExpectedSetSoundControlFlagPrologue)) != 0) {
        DebugWrite(
            "unsupported speed.exe: sound-control flag signature mismatch; "
            "pause-transition HUD/siren hook disabled");
        return false;
    }

    constexpr std::size_t stolenSize =
        sizeof(kExpectedSetSoundControlFlagPrologue);
    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + cpa::x86::RelativeBranchSize, MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = cpa::x86::JumpRelative;
    const std::int32_t jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(
            trampoline + stolenSize + cpa::x86::RelativeBranchSize));
    std::memcpy(
        trampoline + stolenSize + 1, &jumpBack,
        sizeof(jumpBack));
    m_hooks.m_pSetSoundControlFlagTrampoline = trampoline;
    m_hooks.m_pSetSoundControlFlag =
        reinterpret_cast<SetSoundControlFlagFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize, PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        m_hooks.m_pSetSoundControlFlag = nullptr;
        m_hooks.m_pSetSoundControlFlagTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = cpa::x86::JumpRelative;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(
            m_callbacks.HookSetSoundControlFlag) -
        reinterpret_cast<std::intptr_t>(target + cpa::x86::RelativeBranchSize));
    std::memcpy(
        target + 1, &jumpToHook, sizeof(jumpToHook));
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), target, stolenSize);

    m_hooks.m_bSoundControlFlagInstalled = true;
    DebugWrite("sound-control pause transition hook installed");
    return true;
}

bool GameHookInstaller::InstallCarSfxSirenBindHook() {
    if (m_hooks.m_bCarSfxBindInstalled) return true;
    auto** table = reinterpret_cast<void**>(
        GameMemory::Rebase(game::address::vtable::CarSfxSiren));
    auto** slot = table + game::slot::CarSfxBind;
    auto** updateSlot = table + game::slot::CarSfxUpdateSound;
    auto* updateTarget = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(game::address::function::UpdateCarSfxSiren));
    if (!GameMemory::IsReadable(slot) ||
        *slot != reinterpret_cast<void*>(
                     GameMemory::Rebase(game::address::function::BindCarSfxSiren))) {
        DebugWrite(
            "unsupported speed.exe: CARSFX_Siren bind vtable mismatch; "
            "player siren controller activation disabled");
        return false;
    }
    if (!GameMemory::IsReadable(updateSlot) || *updateSlot != updateTarget ||
        !GameMemory::IsReadable(
            updateTarget,
            sizeof(kExpectedUpdateCarSfxSirenPrologue)) ||
        std::memcmp(
            updateTarget,
            kExpectedUpdateCarSfxSirenPrologue,
            sizeof(kExpectedUpdateCarSfxSirenPrologue)) != 0) {
        DebugWrite(
            "unsupported speed.exe: CARSFX_Siren update ABI mismatch; "
            "player siren controller activation disabled");
        return false;
    }
    DWORD oldProtect = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtect)) {
        DebugWrite("failed to make CARSFX_Siren vtable writable");
        return false;
    }
    m_hooks.m_pCarSfxSirenBind = reinterpret_cast<CarSfxBindFn>(*slot);
    *slot = reinterpret_cast<void*>(m_callbacks.HookCarSfxSirenBind);
    DWORD ignored = 0;
    VirtualProtect(slot, sizeof(void*), oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
    m_hooks.m_bCarSfxBindInstalled = true;
    DebugWrite("CARSFX_Siren player binding hook installed");
    return true;
}

bool GameHookInstaller::InstallCarSfxContainerRecorderHook() {
    if (m_hooks.m_bCarSfxContainerInstalled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(game::address::function::InitializeCarSfxContainer));
    if (!GameMemory::IsReadable(target, sizeof(kExpectedInitializeCarSfxPrologue)) ||
        std::memcmp(
            target, kExpectedInitializeCarSfxPrologue,
            sizeof(kExpectedInitializeCarSfxPrologue)) != 0) {
        DebugWrite(
            "unsupported speed.exe: CARSFX container initializer mismatch; "
            "late player siren disabled");
        return false;
    }

    constexpr std::size_t stolenSize =
        sizeof(kExpectedInitializeCarSfxPrologue);
    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + cpa::x86::RelativeBranchSize, MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = cpa::x86::JumpRelative;
    const std::int32_t jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(
            trampoline + stolenSize + cpa::x86::RelativeBranchSize));
    std::memcpy(
        trampoline + stolenSize + 1, &jumpBack,
        sizeof(jumpBack));
    m_hooks.m_pCarSfxContainerTrampoline = trampoline;
    m_hooks.m_pInitializeCarSfxContainer =
        reinterpret_cast<InitializeCarSfxContainerFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        m_hooks.m_pInitializeCarSfxContainer = nullptr;
        m_hooks.m_pCarSfxContainerTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = cpa::x86::JumpRelative;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(
            m_callbacks.HookInitializeCarSfxContainer) -
        reinterpret_cast<std::intptr_t>(target + cpa::x86::RelativeBranchSize));
    std::memcpy(target + 1, &jumpToHook, sizeof(jumpToHook));
    for (std::size_t i = cpa::x86::RelativeBranchSize; i < stolenSize; ++i) {
        target[i] = cpa::x86::Nop;
    }
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), target, stolenSize);

    m_hooks.m_bCarSfxContainerInstalled = true;
    DebugWrite("CARSFX completed-container recorder hook installed");
    return true;
}

}  // namespace cpa::hooks
