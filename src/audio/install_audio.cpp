#include "platform/x86.hpp"
#include "platform/logger.hpp"
#include "game/game_hook_installer.hpp"

#include <cstring>

#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/executable_profile.hpp"

namespace cpa::hooks
{
using namespace cpa::profile;

bool GameHookInstaller::InstallMusicFlowSetControlDetour()
{
    if (m_hooks.m_bMusicFlowSetControlInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::MusicFlowSetControl));
    if (!GameMemory::MatchesBytes(target, kExpectedMusicFlowSetControlPrologue))
    {
        NFSLogWarning("MusicFlow Control signature mismatch; pursuit stem arbitration disabled");
        return false;
    }

    // mov eax,[absolute] + test eax,eax. Stop before the relative JE so
    // the trampoline contains no relocated branch.
    constexpr std::size_t stolenSize = 7u;
    if (!CodePatcher::InstallDetour(
        target,
        stolenSize,
        m_callbacks.HookMusicFlowSetControl,
        m_hooks.m_pMusicFlowSetControl,
        m_hooks.m_pMusicFlowSetControlTrampoline
    ))
    {
        return false;
    }

    m_hooks.m_bMusicFlowSetControlInstalled = true;
    NFSLog("MusicFlow Control arbitration hook installed");
    return true;
}

bool GameHookInstaller::InstallMusicFlowStopInteractiveDetour()
{
    if (m_hooks.m_bMusicFlowStopInteractiveInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        game::address::function::MusicFlowStopInteractive
    ));
    constexpr std::size_t stolenSize = sizeof(kExpectedMusicFlowStopInteractivePrologue);
    if (!GameMemory::MatchesBytes(target, kExpectedMusicFlowStopInteractivePrologue, stolenSize))
    {
        NFSLogWarning("MusicFlow StopInteractive signature mismatch; pursuit score hold disabled");
        return false;
    }

    // push ebx; push esi; mov esi,ecx; mov eax,[esi+148h].  The copied
    // instructions have no relative operands and can execute unchanged in
    // the trampoline.
    if (!CodePatcher::InstallDetour(
        target,
        stolenSize,
        m_callbacks.HookMusicFlowStopInteractive,
        m_hooks.m_pMusicFlowStopInteractive,
        m_hooks.m_pMusicFlowStopInteractiveTrampoline
    ))
    {
        return false;
    }

    m_hooks.m_bMusicFlowStopInteractiveInstalled = true;
    m_callbacks.OnMusicStopOriginalReady();
    NFSLog("MusicFlow active-pursuit StopInteractive guard installed");
    return true;
}

bool GameHookInstaller::InstallMusicFlowStartLicensedDetour()
{
    if (m_hooks.m_bMusicFlowStartLicensedInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::MusicFlowStartLicensed));
    constexpr std::size_t stolenSize = sizeof(kExpectedMusicFlowStartLicensedPrologue);
    if (!GameMemory::MatchesBytes(target, kExpectedMusicFlowStartLicensedPrologue, stolenSize))
    {
        NFSLogWarning("MusicFlow StartLicensed signature mismatch; licensed takeover guard disabled");
        return false;
    }

    // push esi; mov esi,ecx; mov eax,[esi+148h].  This is the complete
    // branch-free prologue preceding the mode-2 write.
    if (!CodePatcher::InstallDetour(
        target,
        stolenSize,
        m_callbacks.HookMusicFlowStartLicensed,
        m_hooks.m_pMusicFlowStartLicensed,
        m_hooks.m_pMusicFlowStartLicensedTrampoline
    ))
    {
        return false;
    }

    m_hooks.m_bMusicFlowStartLicensedInstalled = true;
    NFSLog("MusicFlow active-pursuit StartLicensed guard installed");
    return true;
}

bool GameHookInstaller::InstallEaxCopLostVisualHook()
{
    if (m_hooks.m_bEaxCopLostVisualInstalled)
    {
        return true;
    }
    auto** table = reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::EaxCop));
    void** slot = table + game::slot::EaxCopLostVisual;
    void* expected = reinterpret_cast<void*>(GameMemory::Rebase(game::address::function::EaxCopLostVisual));
    if (!GameMemory::IsReadable(slot, sizeof(*slot)) || *slot != expected || !GameMemory::IsReadable(
            expected,
            sizeof(kExpectedEaxCopLostVisualPrologue)
        ) || std::memcmp(expected, kExpectedEaxCopLostVisualPrologue, sizeof(kExpectedEaxCopLostVisualPrologue)) != 0)
    {
        NFSLogWarning("EAXCop LostVisual vtable mismatch; hand-off suppression disabled");
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &oldProtect))
    {
        return false;
    }
    m_hooks.m_pEaxCopLostVisual = reinterpret_cast<EaxCopLostVisualFn>(*slot);
    *slot = reinterpret_cast<void*>(m_callbacks.HookEaxCopLostVisual);
    DWORD ignored = 0;
    VirtualProtect(slot, sizeof(*slot), oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), slot, sizeof(*slot));

    m_hooks.m_bEaxCopLostVisualInstalled = true;
    NFSLog("EAXCop LostVisual hand-off guard installed");
    return true;
}

bool GameHookInstaller::InstallSoundAiSyncPursuitHook()
{
    if (m_hooks.m_bSoundAiSyncPursuitInstalled)
    {
        return true;
    }
    auto* call = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::callsite::SoundAiSyncPursuit));
    constexpr std::size_t callSize = sizeof(kExpectedSoundAiSyncPursuitCall);
    if (!GameMemory::MatchesBytes(call, kExpectedSoundAiSyncPursuitCall, callSize))
    {
        NFSLogWarning("SoundAI SyncPursuit call mismatch; " "native police radio disabled");
        return false;
    }

    m_hooks.m_pSoundAiSyncPursuit = reinterpret_cast<SoundAiSyncPursuitFn>(GameMemory::Rebase(
        game::address::function::SoundAiSyncPursuit
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<void*>(m_hooks.m_pSoundAiSyncPursuit)))
    {
        m_hooks.m_pSoundAiSyncPursuit = nullptr;
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(call, callSize, PAGE_EXECUTE_READWRITE, &oldProtect))
    {
        m_hooks.m_pSoundAiSyncPursuit = nullptr;
        return false;
    }
    const std::int32_t displacement = reinterpret_cast<std::intptr_t>(m_callbacks.HookSoundAiSyncPursuit) -
                                      reinterpret_cast<std::intptr_t>(call + callSize);
    call[0] = x86::CallRelative;
    std::memcpy(call + 1, &displacement, sizeof(displacement));
    DWORD ignored = 0;
    VirtualProtect(call, callSize, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), call, callSize);

    m_hooks.m_bSoundAiSyncPursuitInstalled = true;
    NFSLog("native SoundAI police-radio pursuit bridge installed");
    return true;
}

bool GameHookInstaller::InstallSoundAiUpdateVoiceActorsHook()
{
    if (m_hooks.m_bSoundAiUpdateVoiceActorsInstalled)
    {
        return true;
    }
    auto* call = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::callsite::SoundAiUpdateVoiceActors));
    constexpr std::size_t callSize = sizeof(kExpectedSoundAiUpdateVoiceActorsCall);
    if (!GameMemory::MatchesBytes(call, kExpectedSoundAiUpdateVoiceActorsCall, callSize))
    {
        NFSLogWarning("SoundAI UpdateVoiceActors call mismatch; " "selected-offender context bridge disabled");
        return false;
    }

    m_hooks.m_pSoundAiUpdateVoiceActors = reinterpret_cast<SoundAiSyncPursuitFn>(GameMemory::Rebase(
        game::address::function::SoundAiUpdateVoiceActors
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<void*>(m_hooks.m_pSoundAiUpdateVoiceActors)))
    {
        m_hooks.m_pSoundAiUpdateVoiceActors = nullptr;
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(call, callSize, PAGE_EXECUTE_READWRITE, &oldProtect))
    {
        m_hooks.m_pSoundAiUpdateVoiceActors = nullptr;
        return false;
    }
    const std::int32_t displacement = reinterpret_cast<std::intptr_t>(m_callbacks.HookSoundAiUpdateVoiceActors) -
                                      reinterpret_cast<std::intptr_t>(call + callSize);
    call[0] = x86::CallRelative;
    std::memcpy(call + 1, &displacement, sizeof(displacement));
    DWORD ignored = 0;
    VirtualProtect(call, callSize, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), call, callSize);

    m_hooks.m_bSoundAiUpdateVoiceActorsInstalled = true;
    NFSLog("native SoundAI selected-offender speech context bridge installed");
    return true;
}

bool GameHookInstaller::InstallSoundAiUpdatePoliceVehiclesHook()
{
    if (m_hooks.m_bSoundAiUpdatePoliceVehiclesInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        game::address::function::SoundAiUpdatePoliceVehicles
    ));
    constexpr std::size_t stolenSize = sizeof(kExpectedSoundAiUpdatePoliceVehiclesPrologue);
    if (!GameMemory::MatchesBytes(target, kExpectedSoundAiUpdatePoliceVehiclesPrologue, stolenSize))
    {
        NFSLogWarning("SoundAI police-observation signature mismatch; " "PlayerCar pursuit-music input disabled");
        return false;
    }

    if (!CodePatcher::InstallDetour(
        target,
        stolenSize,
        m_callbacks.HookSoundAiUpdatePoliceVehicles,
        m_hooks.m_pSoundAiUpdatePoliceVehicles,
        m_hooks.m_pSoundAiUpdatePoliceVehiclesTrampoline
    ))
    {
        return false;
    }

    m_hooks.m_bSoundAiUpdatePoliceVehiclesInstalled = true;
    NFSLogDebug("PlayerCar added to native SoundAI police-observation aggregate");
    return true;
}

bool GameHookInstaller::InstallFinalAudioSnapshotHook()
{
    if (m_hooks.m_bFinalAudioSnapshotInstalled)
    {
        return true;
    }

    auto* call = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        game::address::callsite::BuildVehicleAudioSnapshot
    ));
    if (!GameMemory::MatchesBytes(call, kExpectedBuildAudioSnapshotCall))
    {
        NFSLogWarning("unsupported speed.exe: final audio snapshot call mismatch; " "player siren state hook disabled");
        return false;
    }

    m_hooks.m_pBuildVehicleAudioSnapshot = reinterpret_cast<BuildVehicleAudioSnapshotFn>(GameMemory::Rebase(
        game::address::function::BuildVehicleAudioSnapshot
    ));

    DWORD oldProtect = 0;
    if (!VirtualProtect(call, sizeof(kExpectedBuildAudioSnapshotCall), PAGE_EXECUTE_READWRITE, &oldProtect))
    {
        NFSLogError("failed to make final audio snapshot call writable");
        return false;
    }
    const std::int32_t jumpToHook = reinterpret_cast<std::intptr_t>(m_callbacks.HookBuildVehicleAudioSnapshot) -
                                    reinterpret_cast<std::intptr_t>(call + x86::RelativeBranchSize);
    call[0] = x86::CallRelative;
    std::memcpy(call + 1, &jumpToHook, sizeof(jumpToHook));
    DWORD ignored = 0;
    VirtualProtect(call, sizeof(kExpectedBuildAudioSnapshotCall), oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), call, sizeof(kExpectedBuildAudioSnapshotCall));

    m_hooks.m_bFinalAudioSnapshotInstalled = true;
    NFSLog("final player siren audio snapshot hook installed");
    return true;
}

bool GameHookInstaller::InstallSoundControlFlagHook()
{
    if (m_hooks.m_bSoundControlFlagInstalled)
    {
        return true;
    }
    // Also owns HUD visibility on pause, including with sirens disabled.

    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::SetSoundControlFlag));
    if (!GameMemory::MatchesBytes(target, kExpectedSetSoundControlFlagPrologue))
    {
        NFSLogWarning(
            "unsupported speed.exe: sound-control flag signature mismatch; " "pause-transition HUD/siren hook disabled"
        );
        return false;
    }

    constexpr std::size_t stolenSize = sizeof(kExpectedSetSoundControlFlagPrologue);
    if (!CodePatcher::InstallDetour(
        target,
        stolenSize,
        m_callbacks.HookSetSoundControlFlag,
        m_hooks.m_pSetSoundControlFlag,
        m_hooks.m_pSetSoundControlFlagTrampoline
    ))
    {
        return false;
    }

    m_hooks.m_bSoundControlFlagInstalled = true;
    NFSLog("sound-control pause transition hook installed");
    return true;
}

bool GameHookInstaller::InstallCarSfxSirenBindHook()
{
    if (m_hooks.m_bCarSfxBindInstalled)
    {
        return true;
    }
    auto** table = reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::CARSFX_Siren));
    auto** slot = table + game::slot::CarSfxBind;
    auto** updateSlot = table + game::slot::CarSfxUpdateSound;
    auto* updateTarget = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        game::address::function::UpdateCarSfxSiren
    ));
    if (!GameMemory::IsReadable(slot) || *slot != reinterpret_cast<void*>(GameMemory::Rebase(
            game::address::function::BindCarSfxSiren
        )))
    {
        NFSLogWarning(
            "unsupported speed.exe: CARSFX_Siren bind vtable mismatch; " "player siren controller activation disabled"
        );
        return false;
    }
    if (!GameMemory::IsReadable(updateSlot) || *updateSlot != updateTarget || !GameMemory::IsReadable(
            updateTarget,
            sizeof(kExpectedUpdateCarSfxSirenPrologue)
        ) || std::memcmp(
            updateTarget,
            kExpectedUpdateCarSfxSirenPrologue,
            sizeof(kExpectedUpdateCarSfxSirenPrologue)
        ) != 0)
    {
        NFSLogWarning(
            "unsupported speed.exe: CARSFX_Siren update ABI mismatch; " "player siren controller activation disabled"
        );
        return false;
    }
    DWORD oldProtect = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtect))
    {
        NFSLogError("failed to make CARSFX_Siren vtable writable");
        return false;
    }
    m_hooks.m_pCarSfxSirenBind = reinterpret_cast<CarSfxBindFn>(*slot);
    *slot = reinterpret_cast<void*>(m_callbacks.HookCarSfxSirenBind);
    DWORD ignored = 0;
    VirtualProtect(slot, sizeof(void*), oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
    m_hooks.m_bCarSfxBindInstalled = true;
    NFSLog("CARSFX_Siren player binding hook installed");
    return true;
}

bool GameHookInstaller::InstallCarSfxContainerRecorderHook()
{
    if (m_hooks.m_bCarSfxContainerInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        game::address::function::InitializeCarSfxContainer
    ));
    if (!GameMemory::MatchesBytes(target, kExpectedInitializeCarSfxPrologue))
    {
        NFSLogWarning("unsupported speed.exe: CARSFX container initializer mismatch; " "late player siren disabled");
        return false;
    }

    constexpr std::size_t stolenSize = sizeof(kExpectedInitializeCarSfxPrologue);
    if (!CodePatcher::InstallDetour(
        target,
        stolenSize,
        m_callbacks.HookInitializeCarSfxContainer,
        m_hooks.m_pInitializeCarSfxContainer,
        m_hooks.m_pCarSfxContainerTrampoline
    ))
    {
        return false;
    }

    m_hooks.m_bCarSfxContainerInstalled = true;
    NFSLog("CARSFX completed-container recorder hook installed");
    return true;
}
} // namespace cpa::hooks
