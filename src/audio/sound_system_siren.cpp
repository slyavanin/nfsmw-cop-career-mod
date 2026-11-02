#include "ui/hud/race_hud.hpp"
#include "platform/logger.hpp"
#include "audio/sound_system.hpp"
#include "game/game.hpp"
#include "platform/sdk.hpp"

#include "audio/audio_constants.hpp"
#include "audio/siren_math.hpp"
#include "core/numeric_constants.hpp"
#include "game/game_hooks.hpp"
#include "game/police_hook_state.hpp"
#include "ui/hud/hud_system.hpp"
#include <NFSMODSDK/Game.MW05/Constants.h>
#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>
#include <NFSMODSDK/Game.MW05/Audio/VehicleAudio.h>
#include <NFSMODSDK/Game.MW05/Audio/AudioManager.h>
#include <NFSMODSDK/Game.MW05/MW05.h>
#include "pursuit/pursuit_constants.hpp"
#include "pursuit/pursuit_system.hpp"
#include "pursuit/targeting_component.hpp"
#include "race/race_system.hpp"
#include "game/police_configuration.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace cpa::runtime
{
using namespace cpa::hooks;

bool CSoundSystem::IsGameAudioPaused()
{
    return mw05::AudioManager::IsMenuPaused();
}

void CSoundSystem::UpdatePlayerSirenMixer()
{
    const bool pitchChanged = UpdatePlayerSirenPitch();
    const bool shouldMute = IsGameAudioPaused() || g_pGame->pUI->pFrontend->IsServiceScreenActive() || !g_pGame->pPursuit->
                            IsPolicePlayerMode(nullptr, nullptr) || m_siren.GetState().m_nLiveState == kNativeSirenOff;
    const bool muteChanged = shouldMute != m_siren.GetState().m_bMixerMuted;
    if (muteChanged)
    {
        SetPlayerSirenMixerMuted(shouldMute);
    }
    else
    {
        const auto previousVolume = m_siren.GetState().m_activeMixer.GetPrimaryVoiceControl();
        if (!shouldMute)
        {
            m_siren.GetState().m_activeMixer.SetSirenVolumePercent(GetPlayerSirenVolumePercent());
        }
        if (pitchChanged || previousVolume != m_siren.GetState().m_activeMixer.GetPrimaryVoiceControl())
        {
            SubmitPlayerSirenMixer();
        }
    }
}

void CSoundSystem::OnServiceFrontendOpening()
{
    // Package startup can suspend HUD ticks without setting the audio pause flag.
    if (g_pGame->pPlatform->GetConfiguration().m_bSirenEnabled)
    {
        SetPlayerSirenMixerMuted(true);
    }
}

void CSoundSystem::OnSetSoundControlFlag(int enabled, int flagIndex, int source)
{
    PrepareAudioPauseTransition(enabled, flagIndex);
    g_pGame->pPlatform->GetHooks().m_pSetSoundControlFlag(enabled, flagIndex, source);
    CompleteAudioPauseTransition(enabled, flagIndex);
}

void CSoundSystem::PrepareAudioPauseTransition(int enabled, int flagIndex)
{
    constexpr int kPauseMenuFlagIndex = 1;
    const bool pauseTransition = flagIndex == kPauseMenuFlagIndex;

    if (pauseTransition)
    {
        g_pGame->pUI->pHUD->ResetRacePanelClock();
    }

    // HUD updates stop before the pause menu becomes active. Mute the
    // existing voice first so the gain reaches the audio backend while the
    // normal CARSFX update path is still running.
    if (pauseTransition && enabled != 0)
    {
        // No further HUD tick is guaranteed until resume. Re-resolve the
        // overlay here instead of keeping a HudWidgetArray pointer alive.
        g_pGame->pUI->pHUD->GetHud().HideCustomTargetPanel();
        if (g_pGame->pCareer->HasActivePoliceCareer())
        {
            nfs::RaceHud().SetMilestonesVisible(false);
        }
        if (g_pGame->pPlatform->GetConfiguration().m_bSirenEnabled)
        {
            SetPlayerSirenMixerMuted(true);
        }
    }
}

void CSoundSystem::CompleteAudioPauseTransition(int enabled, int flagIndex)
{
    constexpr int kPauseMenuFlagIndex = 1;
    const bool pauseTransition = flagIndex == kPauseMenuFlagIndex;

    // Restore only after the game has cleared its native pause state. The
    // regular detector remains authoritative if the clear was rejected.
    if (pauseTransition && enabled == 0 && g_pGame->pPlatform->GetConfiguration().m_bSirenEnabled)
    {
        UpdatePlayerSirenMixer();
    }
}

void CSoundSystem::UpdatePoliceSirenBackingState()
{
    if (!g_pGame->pPlatform->GetConfiguration().m_bSirenEnabled)
    {
        m_siren.GetState().m_nLiveState = kNativeSirenOff;
        return;
    }
    native::ISimable* playerSimable = nullptr;
    if (!g_pGame->pPursuit->IsPolicePlayerMode(nullptr, &playerSimable))
    {
        m_siren.GetState().m_nLiveState = kNativeSirenOff;
        return;
    }
    // Retain the exact owner after the race ends. The results screen stops
    // regular HUD updates, but the final audio snapshot can still use this
    // identity to commit the native off sentinel instead of leaving the last
    // gameplay state latched.
    m_siren.GetState().m_pPlayerSimable = playerSimable;

    ApplySirenMode(CalculateDesiredSirenMode());
    if (!m_siren.GetDiagnostics().m_bConfiguredStateLogged)
    {
        NFSLog("player siren follows native IPursuitAI pursuit state");
        m_siren.GetDiagnostics().m_bConfiguredStateLogged = true;
    }

    BindPlayerSirenAudio(playerSimable);
}

int CSoundSystem::CalculateDesiredSirenMode()
{
    // The player's siren must follow its police role, not merely the COP*
    // vehicle name. Patrol keeps the voice stopped; native AIPursuit methods
    // switch the adapter state on when the player actually joins a chase.
    // A busted pursuit remains allocated for its post-arrest sequence, so
    // its terminal state must override the still-live participant adapter.
    auto& sirenState = m_siren.GetState();
    int desiredMode = kNativeSirenOff;
    if (IsPolicePlayerEmergencyEquipmentActive())
    {
        desiredMode = g_pGame->pPlatform->GetConfiguration().m_nSirenOnState == kNativeSirenAlternate
                          ? kNativeSirenAlternate
                          : kNativeSirenNormal;
        const auto pursuit = g_pGame->pPursuit->GetActivePursuit();
        const auto& player = g_pGame->pPlayer->GetPolicePlayer().GetTransport();
        const nfs::IVehicle target = g_pGame->pVehicles->GetSimable(pursuit.GetTargetSimable()).GetVehicle();
        Vector3 playerPositionValue{};
        const Vector3* playerPosition = player.TryGetPosition(playerPositionValue) ? &playerPositionValue : nullptr;
        const Vector3* targetPosition = target.GetPosition();
        if (pursuit.IsValid() && !pursuit.IsInCooldown() && playerPosition && targetPosition)
        {
            const float dx = playerPosition->x - targetPosition->x;
            const float dz = playerPosition->z - targetPosition->z;
            const float closeRange = sirenState.m_nLiveState == kNativeSirenNormal ? 55.0f : 35.0f;
            const float fastSpeed = sirenState.m_nLiveState == kNativeSirenAlternate ? 29.0f : 34.0f;
            if (g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().canSeeTarget && dx * dx + dz * dz < closeRange *
                closeRange)
            {
                desiredMode = kNativeSirenNormal;
            }
            else if (player.GetAbsoluteSpeed() >= fastSpeed)
            {
                desiredMode = kNativeSirenAlternate;
            }
        }
    }
    return desiredMode;
}

void CSoundSystem::ApplySirenMode(int desiredMode)
{
    auto& sirenState = m_siren.GetState();
    const DWORD now = GetTickCount();
    if (desiredMode == kNativeSirenOff || sirenState.m_nLiveState == kNativeSirenOff || (
            !IsGameAudioPaused() && now - sirenState.m_dwModeChangedAt >= 2500u))
    {
        if (sirenState.m_nLiveState != desiredMode)
        {
            sirenState.m_nLiveState = desiredMode;
            sirenState.m_dwModeChangedAt = now;
        }
    }
}

void CSoundSystem::BindPlayerSirenAudio(native::ISimable* playerSimable)
{
    const auto activeAudio = GetVehicleAudio();
    const int count = activeAudio.GetCount();
    for (int i = 0; i < count; ++i)
    {
        auto* component = activeAudio.GetComponent(i);
        if (!component)
        {
            continue;
        }
        auto* body = component->GetVehicle();
        auto* audioState = component->GetState();
        if (!m_siren.GetDiagnostics().m_bCopAudioDumped && g_pGame->pPlatform->pMemory->IsReadable(body) && *
            reinterpret_cast<void**>(body) == reinterpret_cast<void*>(g_pGame->pPlatform->pMemory->Rebase(
                mw05::address::vtable::CopVehicle
            )))
        {
            LogDebugAudioState("AI CopCar", audioState);
            m_siren.GetDiagnostics().m_bCopAudioDumped = true;
        }
        if (!g_pGame->pPlatform->pMemory->IsReadable(body, mw05::PhysicsVehicle::MinimumReadableSize) || body->GetSimable()
            != playerSimable)
        {
            continue;
        }
        if (!g_pGame->pPlatform->pMemory->IsReadable(audioState, mw05::VehicleAudioState::MinimumReadableSize))
        {
            continue;
        }
        auto* currentOwner = m_siren.FindContainer(audioState);
        if (currentOwner)
        {
            EnsurePlayerSiren(currentOwner, audioState);
        }
        if (!m_siren.GetDiagnostics().m_bAudioComponentLogged)
        {
            NFSLog("player vehicle audio state found");
            m_siren.GetDiagnostics().m_bAudioComponentLogged = true;
        }
        if (!m_siren.GetDiagnostics().m_bPlayerAudioDumped)
        {
            LogDebugAudioState("police player", audioState);
            m_siren.GetDiagnostics().m_bPlayerAudioDumped = true;
        }
        if (!m_siren.GetDiagnostics().m_bControllerDumped)
        {
            static constexpr std::size_t kLineCapacity = 160;
            char line[kLineCapacity]{};
            wsprintfA(line, "CARSFX_Siren bind calls observed: %ld", m_siren.GetState().m_nBindCount);
            NFSLog(line);

            const bool hasPlayerController = g_pGame->pPlatform->pMemory->IsReadable(
                                                 m_siren.GetState().m_pController,
                                                 mw05::CARSFX_Siren::Size
                                             ) && g_pGame->pPlatform->pMemory->IsReadable(
                                                 m_siren.GetState().m_pOwner,
                                                 mw05::CARSFX_Container::MinimumReadableSize
                                             ) && mw05::CARSFX_Siren::IsInstance(m_siren.GetState().m_pController) &&
                                             m_siren.GetState().m_pOwner->GetState() == audioState;
            if (hasPlayerController)
            {
                LogDebugSirenController("police player", m_siren.GetState().m_pController, m_siren.GetState().m_pOwner);
                LogDebugSirenMixer(
                    m_siren.GetState().m_pController->GetActiveMixer(),
                    m_siren.GetState().m_pController->GetVoice()
                );
                NFSLog("player CARSFX_Siren is bound to the active audio state");
            }
            else
            {
                NFSLog("no current native CARSFX_Siren controller for the player");
            }
            m_siren.GetDiagnostics().m_bControllerDumped = true;
        }
        void* vtable = *reinterpret_cast<void**>(body);
        if (vtable == reinterpret_cast<void*>(g_pGame->pPlatform->pMemory->Rebase(mw05::address::vtable::CopVehicle)) &&
            !m_siren.GetDiagnostics().m_bCopBodyLogged)
        {
            NFSLog("player uses the native CopCar physics body");
            m_siren.GetDiagnostics().m_bCopBodyLogged = true;
        }
        else if (vtable == reinterpret_cast<void*>(g_pGame->pPlatform->pMemory->Rebase(
                     mw05::address::vtable::PlayerVehicle
                 )) && !m_siren.GetDiagnostics().m_bPlayerBodyLogged)
        {
            NFSLog("player uses the native PlayerCar physics body");
            m_siren.GetDiagnostics().m_bPlayerBodyLogged = true;
        }
        else if (vtable == reinterpret_cast<void*>(g_pGame->pPlatform->pMemory->
                                                            Rebase(mw05::address::vtable::AiVehicle)) && !m_siren.
                 GetDiagnostics().m_bAIBodyLogged)
        {
            NFSLog("player uses the native AICar physics body");
            m_siren.GetDiagnostics().m_bAIBodyLogged = true;
        }
        return;
    }
}

bool CSoundSystem::OnBuildVehicleAudioSnapshot(
    mw05::ActiveVehicleAudioComponent* component,
    mw05::VehicleAudioSnapshot* snapshot
)
{
    const bool built = g_pGame->pPlatform->GetHooks().m_pBuildVehicleAudioSnapshot(component, snapshot);
    if (!m_siren.GetDiagnostics().m_bSnapshotHookHit)
    {
        NFSLog("final vehicle audio snapshot hook is receiving frames");
        m_siren.GetDiagnostics().m_bSnapshotHookHit = true;
    }

    if (!built || !g_pGame->pPlatform->GetConfiguration().m_bSirenEnabled || !g_pGame->pPlatform->pMemory->IsReadable(
            component,
            mw05::ActiveVehicleAudioComponent::MinimumReadableSize
        ) || !g_pGame->pPlatform->pMemory->IsReadable(snapshot, mw05::VehicleAudioSnapshot::MinimumReadableSize))
    {
        return built;
    }

    auto* vehicle = component->GetVehicle();
    if (!g_pGame->pPlatform->pMemory->IsReadable(vehicle, mw05::PhysicsVehicle::MinimumReadableSize))
    {
        return built;
    }
    native::ISimable* activePlayerSimable = nullptr;
    const bool policeMode = g_pGame->pPursuit->IsPolicePlayerMode(nullptr, &activePlayerSimable);
    void* sirenOwnerSimable = policeMode ? activePlayerSimable : m_siren.GetState().m_pPlayerSimable;
    if (!sirenOwnerSimable || vehicle->GetSimable() != sirenOwnerSimable)
    {
        return built;
    }

    // Explicitly write the native off sentinel after gameplay. In this
    // executable, zero is still an active siren mode; only -1 makes
    // CARSFX_Siren destroy its AudioVoice and stop the entire 0x61A8
    // event.
    snapshot->GetSirenMode() = policeMode ? m_siren.GetState().m_nLiveState : kNativeSirenOff;
    if (!m_siren.GetDiagnostics().m_bStateApplied)
    {
        NFSLog("final player siren mode committed to audio snapshot");
        m_siren.GetDiagnostics().m_bStateApplied = true;
    }
    return built;
}

void CSoundSystem::OnInitializeCarSfxContainer(mw05::CARSFX_Container* self, std::uint32_t componentMask)
{
    g_pGame->pPlatform->GetHooks().m_pInitializeCarSfxContainer(self, componentMask);
    if (!g_pGame->pPlatform->pMemory->IsReadable(self, mw05::CARSFX_Container::MinimumReadableSize))
    {
        return;
    }
    m_siren.RecordContainer(static_cast<mw05::CARSFX_Container*>(self));
}

void CSoundSystem::OnCarSfxSirenBind(mw05::CARSFX_Siren* self, mw05::CARSFX_Container* owner)
{
    g_pGame->pPlatform->GetHooks().m_pCarSfxSirenBind(self, owner);
    auto* siren = static_cast<mw05::CARSFX_Siren*>(self);
    auto* container = static_cast<mw05::CARSFX_Container*>(owner);
    if (!g_pGame->pPlatform->pMemory->IsReadable(siren, mw05::CARSFX_Siren::Size) || !g_pGame->pPlatform->pMemory->
        IsReadable(container, mw05::CARSFX_Container::MinimumReadableSize))
    {
        return;
    }
    InterlockedIncrement(&m_siren.GetState().m_nBindCount);

    // Capture the player controller after the native bind. In the
    // supported executable the live PlayerCar container has owner type 2,
    // while its VehicleAudioState has type 0. BindCarSfxSiren already
    // populates ActiveOwner for owner types 2, 3, 4, 5 and 12, so preserve
    // that native relationship instead of overwriting it here.
    if (!container->IsPlayerAudio())
    {
        return;
    }
    if (!g_pGame->pPlatform->GetConfiguration().m_bEnabled || !g_pGame->pPlatform->GetConfiguration().m_bSirenEnabled)
    {
        return;
    }
    m_siren.GetState().m_pController = siren;
    m_siren.GetState().m_pOwner = container;
    if (!m_siren.GetDiagnostics().m_bNativeBindLogged)
    {
        NFSLog("native player CARSFX_Siren bound before mixer initialization");
        m_siren.GetDiagnostics().m_bNativeBindLogged = true;
    }
}

void CSoundSystem::LogDebugAudioState(const char* owner, const mw05::VehicleAudioState* state)
{
    if (!owner || !g_pGame->pPlatform->pMemory->IsReadable(state, mw05::VehicleAudioState::MinimumReadableSize))
    {
        return;
    }
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(state);
    static constexpr std::size_t kLineCapacity = 320;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "%s audio: ptr=%p type=%ld siren=%ld legacyA0=%ld " "flags90=%u 94=%u 95=%u 96=%u 97=%u 6c=%u enabled=%u "
        "words78=%08lX/%08lX/%08lX/%08lX/%08lX/%08lX",
        owner,
        state,
        state->GetType(),
        state->GetSirenMode(),
        mw05::GetField<const LONG>(state, mw05::layout::VehicleAudioDiagnosticA0),
        static_cast<unsigned>(bytes[mw05::layout::VehicleAudioDiagnostic90]),
        static_cast<unsigned>(bytes[mw05::layout::VehicleAudioDiagnostic94]),
        static_cast<unsigned>(bytes[mw05::layout::VehicleAudioDiagnostic95]),
        static_cast<unsigned>(bytes[mw05::layout::VehicleAudioDiagnostic96]),
        static_cast<unsigned>(bytes[mw05::layout::VehicleAudioDiagnostic97]),
        static_cast<unsigned>(bytes[mw05::layout::VehicleAudioDiagnostic6C]),
        static_cast<unsigned>(state->GetEnabled()),
        mw05::GetField<const DWORD>(state, mw05::layout::VehicleAudioDiagnostic78),
        mw05::GetField<const DWORD>(state, mw05::layout::VehicleAudioDiagnostic7C),
        mw05::GetField<const DWORD>(state, mw05::layout::VehicleAudioDiagnostic80),
        mw05::GetField<const DWORD>(state, mw05::layout::VehicleAudioDiagnostic84),
        mw05::GetField<const DWORD>(state, mw05::layout::VehicleAudioDiagnostic88),
        mw05::GetField<const DWORD>(state, mw05::layout::VehicleAudioDiagnostic8C)
    );
    NFSLog(line);
}

void CSoundSystem::LogDebugSirenController(
    const char* label,
    const mw05::CARSFX_Siren* controller,
    const mw05::CARSFX_Container* owner
)
{
    if (!label || !g_pGame->pPlatform->pMemory->IsReadable(controller, mw05::CARSFX_Siren::Size) || !g_pGame->pPlatform
        ->pMemory->IsReadable(owner, mw05::CARSFX_Container::MinimumReadableSize))
    {
        return;
    }
    static constexpr std::size_t kLineCapacity = 320;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "%s CARSFX_Siren: self=%p owner=%p ownerType=%ld state=%p "
        "linkC=%p link10=%p primary14=%p active18=%p voice28=%p " "mode38=%ld",
        label,
        controller,
        owner,
        owner->GetOwnerType(),
        owner->GetState(),
        controller->GetPrimaryMixer(),
        controller->GetActiveMixer(),
        controller->GetOwner(),
        controller->GetActiveOwner(),
        controller->GetVoice(),
        controller->GetCachedMode()
    );
    NFSLog(line);
}

void CSoundSystem::LogDebugSirenMixer(const mw05::SirenMixerControls* mixer, const mw05::AudioVoice* voice)
{
    if (!g_pGame->pPlatform->pMemory->IsReadable(mixer, sizeof(*mixer)))
    {
        return;
    }
    static constexpr std::size_t kLineCapacity = 512;
    char line[kLineCapacity]{};
    if (g_pGame->pPlatform->pMemory->IsReadable(voice, mw05::AudioVoice::Size))
    {
        wsprintfA(
            line,
            "player siren mixer: primary=%04lX secondary=%04lX " "pitch=%ld auxiliary=%04lX raw=%08lX/%08lX/%08lX "
            "voice: handle=%p primary=%08lX secondary=%08lX " "pitch=%ld distance=%08lX mode=%ld event=%08lX "
            "reference=%08lX auxiliary=%08lX",
            static_cast<DWORD>(mixer->GetPrimaryVoiceControl()),
            static_cast<DWORD>(mixer->GetSecondaryVoiceControl()),
            mixer->GetPitchCents(),
            static_cast<DWORD>(mixer->GetAuxiliaryVoiceControl()),
            mixer->GetPackedVoiceControls(),
            mixer->GetPackedPitchControl(),
            mixer->GetPackedAuxiliaryControl(),
            voice->Handle(),
            voice->GetPrimaryControl(),
            voice->GetSecondaryControl(),
            voice->GetPitch(),
            voice->GetDistanceAttenuation(),
            voice->GetSirenMode(),
            voice->GetEventId(),
            voice->GetReferenceLevel(),
            voice->GetAuxiliaryControl()
        );
    }
    else
    {
        wsprintfA(
            line,
            "player siren mixer: primary=%04lX secondary=%04lX " "pitch=%ld auxiliary=%04lX raw=%08lX/%08lX/%08lX "
            "voice unavailable",
            static_cast<DWORD>(mixer->GetPrimaryVoiceControl()),
            static_cast<DWORD>(mixer->GetSecondaryVoiceControl()),
            mixer->GetPitchCents(),
            static_cast<DWORD>(mixer->GetAuxiliaryVoiceControl()),
            mixer->GetPackedVoiceControls(),
            mixer->GetPackedPitchControl(),
            mixer->GetPackedAuxiliaryControl()
        );
    }
    NFSLog(line);
}

bool CSoundSystem::EnsurePlayerSiren(mw05::CARSFX_Container* owner, mw05::VehicleAudioState* audioState)
{
    if (!g_pGame->pPlatform->pMemory->IsReadable(owner, mw05::CARSFX_Container::MinimumReadableSize) || owner->GetState()
        != audioState)
    {
        return false;
    }
    if (m_siren.GetState().m_pController != m_siren.GetState().m_pPendingInitialization &&
        mw05::CARSFX_Siren::IsInstance(m_siren.GetState().m_pController) && g_pGame->pPlatform->pMemory->IsReadable(
            m_siren.GetState().m_pOwner,
            mw05::CARSFX_Container::MinimumReadableSize
        ) && m_siren.GetState().m_pOwner->GetState() == audioState)
    {
        return true;
    }

    mw05::CARSFX_Siren* siren = nullptr;
    const auto preparation = owner->PrepareSiren(siren);
    using Status = mw05::CARSFX_Container::SirenPreparationStatus;
    if (preparation == Status::Existing && siren != m_siren.GetState().m_pPendingInitialization)
    {
        m_siren.GetState().m_pController = siren;
        m_siren.GetState().m_pOwner = owner;
        return true;
    }
    if (preparation != Status::Created && preparation != Status::Existing)
    {
        if (preparation == Status::UnsupportedMixers)
        {
            NFSLogWarning("unsupported speed.exe: CARSFX fallback mixer mismatch");
        }
        else if (preparation == Status::UnsupportedFactory)
        {
            NFSLogWarning("unsupported speed.exe: CARSFX_Siren factory mismatch");
        }
        return false;
    }
    // The native bind callback can already publish m_pController. Keep this
    // separate readiness marker until both mixer assignment and Initialize succeed.
    m_siren.GetState().m_pPendingInitialization = siren;
    if (!g_pGame->pPlatform->pMemory->IsReadable(siren->GetPrimaryMixer(), sizeof(m_siren.GetState().m_primaryMixer)) || !
        g_pGame->pPlatform->pMemory->IsReadable(siren->GetActiveMixer(), sizeof(m_siren.GetState().m_activeMixer)))
    {
        return false;
    }
    if (siren->GetPrimaryMixer() != &m_siren.GetState().m_primaryMixer || siren->GetActiveMixer() != &m_siren.GetState().
        m_activeMixer)
    {
        std::memcpy(
            &m_siren.GetState().m_primaryMixer,
            siren->GetPrimaryMixer(),
            sizeof(m_siren.GetState().m_primaryMixer)
        );
        std::memcpy(&m_siren.GetState().m_activeMixer, siren->GetActiveMixer(), sizeof(m_siren.GetState().m_activeMixer));
        m_siren.GetState().m_nBasePitchCents = m_siren.GetState().m_activeMixer.GetPitchCents();
        m_siren.GetState().m_nPitchCents = m_siren.GetState().m_nBasePitchCents;
    }
    m_siren.GetState().m_activeMixer.SetSirenVolumePercent(GetPlayerSirenVolumePercent());
    m_siren.GetState().m_bMixerMuted = IsGameAudioPaused() || g_pGame->pUI->pFrontend->IsServiceScreenActive() || m_siren.GetState().
                                       m_nLiveState == kNativeSirenOff || !g_pGame->pPursuit->IsPolicePlayerMode(
                                           nullptr,
                                           nullptr
                                       );
    if (m_siren.GetState().m_bMixerMuted)
    {
        m_siren.GetState().m_activeMixer.SetMuted();
    }
    siren->GetPrimaryMixer() = &m_siren.GetState().m_primaryMixer;
    siren->GetActiveMixer() = &m_siren.GetState().m_activeMixer;
    if (!siren->Initialize())
    {
        return false;
    }

    m_siren.GetState().m_pPendingInitialization = nullptr;
    m_siren.GetState().m_pController = siren;
    m_siren.GetState().m_pOwner = owner;
    if (!m_siren.GetDiagnostics().m_bDeferredCreatedLogged)
    {
        NFSLog("player CARSFX_Siren created with native fallback mixers");
        m_siren.GetDiagnostics().m_bDeferredCreatedLogged = true;
    }
    return true;
}

void CSoundSystem::SubmitPlayerSirenMixer()
{
    auto* siren = m_siren.GetState().m_pController;
    if (siren == m_siren.GetState().m_pPendingInitialization || !g_pGame->pPlatform->pMemory->
                                                                          IsReadable(siren, mw05::CARSFX_Siren::Size) ||
        !mw05::CARSFX_Siren::IsInstance(siren) || siren->GetActiveMixer() != &m_siren.GetState().m_activeMixer)
    {
        return;
    }

    // During pause the normal CARSFX frame pass is suspended. Submit one
    // update to the already existing voice so the gain transition is applied
    // immediately. Voice() remains intact, so this cannot create a duplicate.
    siren->UpdateSound();
}

void CSoundSystem::SetPlayerSirenMixerMuted(bool shouldMute)
{
    if (shouldMute == m_siren.GetState().m_bMixerMuted)
    {
        return;
    }

    if (shouldMute)
    {
        m_siren.GetState().m_activeMixer.SetMuted();
    }
    else
    {
        m_siren.GetState().m_activeMixer.SetSirenVolumePercent(GetPlayerSirenVolumePercent());
    }
    m_siren.GetState().m_bMixerMuted = shouldMute;
    SubmitPlayerSirenMixer();
}

int CSoundSystem::GetPlayerSirenVolumePercent()
{
    if (!g_pGame->pPlatform->GetConfiguration().m_bSirenFollowsGameCarVolume)
    {
        return g_pGame->pPlatform->GetConfiguration().m_nSirenVolumePercent;
    }

    // The fallback siren mixer has no native car-volume input. Convert the
    // live game setting here, where the police siren's volume policy belongs.
    const auto* manager = mw05::AudioManager::Get();
    float volume = 0.0f;
    if (!manager || !manager->ReadCarVolume(volume))
    {
        return 0;
    }
    return static_cast<int>(std::clamp(volume, 0.0f, 1.0f) * numeric::PercentScale +
                            numeric::PositiveIntegerRoundingBias);
}

float CSoundSystem::GetPlayerSirenTimeScale()
{
    const auto* clock = mw05::SimulationClock::Get();
    return clock ? SirenMath::ClampTimeScale(clock->GetTimeScale()) : 1.0f;
}

bool CSoundSystem::UpdatePlayerSirenPitch()
{
    const float timeScale = GetPlayerSirenTimeScale();
    const int pitchCents = SirenMath::CalculatePitchCents(m_siren.GetState().m_nBasePitchCents, timeScale);
    if (pitchCents == m_siren.GetState().m_nPitchCents)
    {
        return false;
    }

    m_siren.GetState().m_activeMixer.SetPitchCents(pitchCents);
    m_siren.GetState().m_nPitchCents = m_siren.GetState().m_activeMixer.GetPitchCents();
    return true;
}
} // namespace cpa::runtime
