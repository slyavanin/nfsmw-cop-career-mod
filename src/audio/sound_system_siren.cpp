#include "audio/sound_system.hpp"
#include "game/game.hpp"
#include "nfs/mw05/types.hpp"

#include "audio/constants/audio_constants.hpp"
#include "audio/siren_math.hpp"
#include "core/calling_conventions.hpp"
#include "core/constants/numeric_constants.hpp"
#include "core/game_memory.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/hud_system.hpp"
#include "nfs/mw05/constants.hpp"
#include "nfs/vehicle.hpp"
#include "nfs/vehicle_audio.hpp"
#include "nfs/mw05/executable_profile.hpp"
#include "nfs/mw05/native.hpp"
#include "pursuit/constants/pursuit_constants.hpp"
#include "pursuit/pursuit_system.hpp"
#include "pursuit/targeting_component.hpp"
#include "race/race_system.hpp"
#include "runtime/types/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace cpa::runtime
{
using namespace cpa::hooks;
using namespace cpa::profile;

bool CSoundSystem::IsGameAudioPaused()
{
    const auto* soundControlFlags = reinterpret_cast<const std::uint32_t*>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::global::SoundControlFlags
    ));
    if (!g_pGame->pPlatform->pMemory->IsReadable(soundControlFlags, sizeof(*soundControlFlags)))
    {
        return false;
    }

    // AudioManager::Paused also becomes true for non-menu audio modes,
    // including Speedbreaker. The dedicated sound-control bit is the
    // authoritative pause-menu state; the setter hook below applies its
    // transition even when regular HUD/audio ticks have already stopped.
    return (*soundControlFlags & game::sound_control_flag::PauseMenu) != 0;
}

void CSoundSystem::UpdatePlayerSirenMixer()
{
    const bool pitchChanged = UpdatePlayerSirenPitch();
    const bool shouldMute = IsGameAudioPaused() || !g_pGame->pPursuit->PolicePlayerMode(nullptr, nullptr) || m_siren.
                            GetState().m_nLiveState == kNativeSirenOff;
    const bool muteChanged = shouldMute != m_siren.GetState().m_bMixerMuted;
    if (muteChanged)
    {
        SetPlayerSirenMixerMuted(shouldMute);
    }
    else
    {
        const auto previousVolume = m_siren.GetState().m_activeMixer.PrimaryVoiceControl();
        if (!shouldMute)
        {
            m_siren.GetState().m_activeMixer.SetSirenVolumePercent(PlayerSirenVolumePercent());
        }
        if (pitchChanged || previousVolume != m_siren.GetState().m_activeMixer.PrimaryVoiceControl())
        {
            SubmitPlayerSirenMixer();
        }
    }
}

void CSoundSystem::OnSetSoundControlFlag(int enabled, int flagIndex, int source)
{
    constexpr int kPauseMenuFlagIndex = 1;
    const bool pauseTransition = flagIndex == kPauseMenuFlagIndex;

    // HUD updates stop before the pause menu becomes active. Mute the
    // existing voice first so the gain reaches the audio backend while the
    // normal CARSFX update path is still running.
    if (pauseTransition && enabled != 0)
    {
        // No further HUD tick is guaranteed until resume. Re-resolve the
        // overlay here instead of keeping a HudWidgetArray pointer alive.
        g_pGame->pHUD->Hud().HideCustomTargetPanel();
        if (g_pGame->pPlatform->Configuration().m_bSirenEnabled)
        {
            SetPlayerSirenMixerMuted(true);
        }
    }

    g_pGame->pPlatform->Hooks().m_pSetSoundControlFlag(enabled, flagIndex, source);

    // Restore only after the game has cleared its native pause state. The
    // regular detector remains authoritative if the clear was rejected.
    if (pauseTransition && enabled == 0 && g_pGame->pPlatform->Configuration().m_bSirenEnabled)
    {
        UpdatePlayerSirenMixer();
    }
}

void CSoundSystem::UpdatePoliceSirenBackingState()
{
    if (!g_pGame->pPlatform->Configuration().m_bSirenEnabled)
    {
        m_siren.GetState().m_nLiveState = kNativeSirenOff;
        return;
    }
    native::ISimable* playerSimable = nullptr;
    if (!g_pGame->pPursuit->PolicePlayerMode(nullptr, &playerSimable))
    {
        m_siren.GetState().m_nLiveState = kNativeSirenOff;
        return;
    }
    // Retain the exact owner after the race ends. The results screen stops
    // regular HUD updates, but the final audio snapshot can still use this
    // identity to commit the native off sentinel instead of leaving the last
    // gameplay state latched.
    m_siren.GetState().m_pPlayerSimable = playerSimable;

    // The player's siren must follow its police role, not merely the COP*
    // vehicle name. Patrol keeps the voice stopped; native AIPursuit methods
    // switch the adapter state on when the player actually joins a chase.
    // A busted pursuit remains allocated for its post-arrest sequence, so
    // its terminal state must override the still-live participant adapter.
    auto& sirenState = m_siren.GetState();
    int desiredMode = kNativeSirenOff;
    if (PolicePlayerEmergencyEquipmentActive())
    {
        desiredMode = g_pGame->pPlatform->Configuration().m_nSirenOnState == kNativeSirenAlternate
                          ? kNativeSirenAlternate
                          : kNativeSirenNormal;
        const auto pursuit = g_pGame->pAI->GetPursuit(g_pGame->pPlayer->Session().activePursuit);
        const auto player = g_pGame->pVehicles->GetVehicle(g_pGame->pPlayer->PolicePlayer().GetVehicle());
        const nfs::IVehicleView target = g_pGame->pVehicles->GetSimable(pursuit.GetTargetSimable()).GetVehicle();
        const Vector3* playerPosition = player.GetPosition();
        const Vector3* targetPosition = target.GetPosition();
        if (pursuit.IsValid() && !pursuit.IsInCooldown() && playerPosition && targetPosition)
        {
            const float dx = playerPosition->x - targetPosition->x;
            const float dz = playerPosition->z - targetPosition->z;
            const float closeRange = sirenState.m_nLiveState == kNativeSirenNormal ? 55.0f : 35.0f;
            const float fastSpeed = sirenState.m_nLiveState == kNativeSirenAlternate ? 29.0f : 34.0f;
            if (g_pGame->pPlayer->PolicePlayer().GetPursuitAI().canSeeTarget && dx * dx + dz * dz < closeRange *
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
    if (!m_siren.GetDiagnostics().m_bConfiguredStateLogged)
    {
        g_pGame->pPlatform->LogMessage("player siren follows native IPursuitAI pursuit state");
        m_siren.GetDiagnostics().m_bConfiguredStateLogged = true;
    }

    const auto activeAudio = GetVehicleAudio();
    const int count = activeAudio.GetCount();
    for (int i = 0; i < count; ++i)
    {
        auto* component = activeAudio.GetComponent(i);
        if (!component)
        {
            continue;
        }
        auto* body = component->Vehicle();
        auto* audioState = component->State();
        if (!m_siren.GetDiagnostics().m_bCopAudioDumped && g_pGame->pPlatform->pMemory->IsReadable(body) && *
            reinterpret_cast<void**>(body) == reinterpret_cast<void*>(g_pGame->pPlatform->pMemory->Rebase(
                game::address::vtable::CopVehicle
            )))
        {
            DebugAudioState("AI CopCar", audioState);
            m_siren.GetDiagnostics().m_bCopAudioDumped = true;
        }
        if (!g_pGame->pPlatform->pMemory->IsReadable(body, game::PhysicsVehicle::MinimumReadableSize) || body->Simable()
            != playerSimable)
        {
            continue;
        }
        if (!g_pGame->pPlatform->pMemory->IsReadable(audioState, game::VehicleAudioState::MinimumReadableSize))
        {
            continue;
        }
        auto* currentOwner = FindPlayerCarSfxContainer(audioState);
        if (currentOwner)
        {
            EnsurePlayerSiren(currentOwner, audioState);
        }
        if (!m_siren.GetDiagnostics().m_bAudioComponentLogged)
        {
            g_pGame->pPlatform->LogMessage("player vehicle audio state found");
            m_siren.GetDiagnostics().m_bAudioComponentLogged = true;
        }
        if (!m_siren.GetDiagnostics().m_bPlayerAudioDumped)
        {
            DebugAudioState("police player", audioState);
            m_siren.GetDiagnostics().m_bPlayerAudioDumped = true;
        }
        if (!m_siren.GetDiagnostics().m_bControllerDumped)
        {
            static constexpr std::size_t kLineCapacity = 160;
            char line[kLineCapacity]{};
            wsprintfA(line, "CARSFX_Siren bind calls observed: %ld", m_siren.GetState().m_nBindCount);
            g_pGame->pPlatform->LogMessage(line);

            const bool hasPlayerController = g_pGame->pPlatform->pMemory->IsReadable(
                                                 m_siren.GetState().m_pController,
                                                 game::CarSfxSiren::Size
                                             ) && g_pGame->pPlatform->pMemory->IsReadable(
                                                 m_siren.GetState().m_pOwner,
                                                 game::CarSfxContainer::MinimumReadableSize
                                             ) && IsCarSfxSiren(m_siren.GetState().m_pController) && m_siren.GetState().
                                             m_pOwner->State() == audioState;
            if (hasPlayerController)
            {
                DebugSirenController("police player", m_siren.GetState().m_pController, m_siren.GetState().m_pOwner);
                DebugSirenMixer(
                    m_siren.GetState().m_pController->ActiveMixer(),
                    m_siren.GetState().m_pController->Voice()
                );
                g_pGame->pPlatform->LogMessage("player CARSFX_Siren is bound to the active audio state");
            }
            else
            {
                g_pGame->pPlatform->LogMessage("no current native CARSFX_Siren controller for the player");
            }
            m_siren.GetDiagnostics().m_bControllerDumped = true;
        }
        void* vtable = *reinterpret_cast<void**>(body);
        if (vtable == reinterpret_cast<void*>(g_pGame->pPlatform->pMemory->Rebase(game::address::vtable::CopVehicle)) &&
            !m_siren.GetDiagnostics().m_bCopBodyLogged)
        {
            g_pGame->pPlatform->LogMessage("player uses the native CopCar physics body");
            m_siren.GetDiagnostics().m_bCopBodyLogged = true;
        }
        else if (vtable == reinterpret_cast<void*>(g_pGame->pPlatform->pMemory->Rebase(
                     game::address::vtable::PlayerVehicle
                 )) && !m_siren.GetDiagnostics().m_bPlayerBodyLogged)
        {
            g_pGame->pPlatform->LogMessage("player uses the native PlayerCar physics body");
            m_siren.GetDiagnostics().m_bPlayerBodyLogged = true;
        }
        else if (vtable == reinterpret_cast<void*>(g_pGame->pPlatform->pMemory->
                                                            Rebase(game::address::vtable::AiVehicle)) && !m_siren.
                 GetDiagnostics().m_bAIBodyLogged)
        {
            g_pGame->pPlatform->LogMessage("player uses the native AICar physics body");
            m_siren.GetDiagnostics().m_bAIBodyLogged = true;
        }
        return;
    }
}

bool CSoundSystem::OnBuildVehicleAudioSnapshot(
    game::ActiveVehicleAudioComponent* component,
    game::VehicleAudioSnapshot* snapshot
)
{
    const bool built = g_pGame->pPlatform->Hooks().m_pBuildVehicleAudioSnapshot(component, snapshot);
    if (!m_siren.GetDiagnostics().m_bSnapshotHookHit)
    {
        g_pGame->pPlatform->LogMessage("final vehicle audio snapshot hook is receiving frames");
        m_siren.GetDiagnostics().m_bSnapshotHookHit = true;
    }

    if (!built || !g_pGame->pPlatform->Configuration().m_bSirenEnabled || !g_pGame->pPlatform->pMemory->IsReadable(
            component,
            game::ActiveVehicleAudioComponent::MinimumReadableSize
        ) || !g_pGame->pPlatform->pMemory->IsReadable(snapshot, game::VehicleAudioSnapshot::MinimumReadableSize))
    {
        return built;
    }

    auto* vehicle = component->Vehicle();
    if (!g_pGame->pPlatform->pMemory->IsReadable(vehicle, game::PhysicsVehicle::MinimumReadableSize))
    {
        return built;
    }
    native::ISimable* activePlayerSimable = nullptr;
    const bool policeMode = g_pGame->pPursuit->PolicePlayerMode(nullptr, &activePlayerSimable);
    void* sirenOwnerSimable = policeMode ? activePlayerSimable : m_siren.GetState().m_pPlayerSimable;
    if (!sirenOwnerSimable || vehicle->Simable() != sirenOwnerSimable)
    {
        return built;
    }

    // Explicitly write the native off sentinel after gameplay. In this
    // executable, zero is still an active siren mode; only -1 makes
    // CARSFX_Siren destroy its AudioVoice and stop the entire 0x61A8
    // event.
    snapshot->SirenMode() = policeMode ? m_siren.GetState().m_nLiveState : kNativeSirenOff;
    if (!m_siren.GetDiagnostics().m_bStateApplied)
    {
        g_pGame->pPlatform->LogMessage("final player siren mode committed to audio snapshot");
        m_siren.GetDiagnostics().m_bStateApplied = true;
    }
    return built;
}

void CSoundSystem::OnInitializeCarSfxContainer(void* self, std::uint32_t componentMask)
{
    g_pGame->pPlatform->Hooks().m_pInitializeCarSfxContainer(self, componentMask);
    if (!g_pGame->pPlatform->pMemory->IsReadable(self, game::CarSfxContainer::MinimumReadableSize))
    {
        return;
    }
    m_siren.RecordContainer(self);
}

void CSoundSystem::OnCarSfxSirenBind(void* self, void* owner)
{
    g_pGame->pPlatform->Hooks().m_pCarSfxSirenBind(self, owner);
    auto* siren = static_cast<game::CarSfxSiren*>(self);
    auto* container = static_cast<game::CarSfxContainer*>(owner);
    if (!g_pGame->pPlatform->pMemory->IsReadable(siren, game::CarSfxSiren::Size) || !g_pGame->pPlatform->pMemory->
        IsReadable(container, game::CarSfxContainer::MinimumReadableSize))
    {
        return;
    }
    InterlockedIncrement(&m_siren.GetState().m_nBindCount);

    // Capture the player controller after the native bind. In the
    // supported executable the live PlayerCar container has owner type 2,
    // while its VehicleAudioState has type 0. BindCarSfxSiren already
    // populates ActiveOwner for owner types 2, 3, 4, 5 and 12, so preserve
    // that native relationship instead of overwriting it here.
    auto* context = container->Context();
    auto* audioState = container->State();
    const bool isPlayerSiren = (g_pGame->pPlatform->pMemory->
                                         IsReadable(context, game::CarSfxContext::MinimumReadableSize) && context->
                                OwnerType() == 0) || (g_pGame->pPlatform->pMemory->IsReadable(
                                                          audioState,
                                                          game::VehicleAudioState::MinimumReadableSize
                                                      ) && audioState->Type() == 0);
    if (!isPlayerSiren)
    {
        return;
    }
    if (!g_pGame->pPlatform->Configuration().m_bEnabled || !g_pGame->pPlatform->Configuration().m_bSirenEnabled)
    {
        return;
    }
    m_siren.GetState().m_pController = siren;
    m_siren.GetState().m_pOwner = container;
    if (!m_siren.GetDiagnostics().m_bNativeBindLogged)
    {
        g_pGame->pPlatform->LogMessage("native player CARSFX_Siren bound before mixer initialization");
        m_siren.GetDiagnostics().m_bNativeBindLogged = true;
    }
}

void CSoundSystem::DebugAudioState(const char* owner, const game::VehicleAudioState* state)
{
    if (!owner || !g_pGame->pPlatform->pMemory->IsReadable(state, game::VehicleAudioState::MinimumReadableSize))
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
        state->Type(),
        state->SirenMode(),
        game::Field<const LONG>(state, game::layout::VehicleAudioDiagnosticA0),
        static_cast<unsigned>(bytes[game::layout::VehicleAudioDiagnostic90]),
        static_cast<unsigned>(bytes[game::layout::VehicleAudioDiagnostic94]),
        static_cast<unsigned>(bytes[game::layout::VehicleAudioDiagnostic95]),
        static_cast<unsigned>(bytes[game::layout::VehicleAudioDiagnostic96]),
        static_cast<unsigned>(bytes[game::layout::VehicleAudioDiagnostic97]),
        static_cast<unsigned>(bytes[game::layout::VehicleAudioDiagnostic6C]),
        static_cast<unsigned>(state->Enabled()),
        game::Field<const DWORD>(state, game::layout::VehicleAudioDiagnostic78),
        game::Field<const DWORD>(state, game::layout::VehicleAudioDiagnostic7C),
        game::Field<const DWORD>(state, game::layout::VehicleAudioDiagnostic80),
        game::Field<const DWORD>(state, game::layout::VehicleAudioDiagnostic84),
        game::Field<const DWORD>(state, game::layout::VehicleAudioDiagnostic88),
        game::Field<const DWORD>(state, game::layout::VehicleAudioDiagnostic8C)
    );
    g_pGame->pPlatform->LogMessage(line);
}

void CSoundSystem::DebugSirenController(
    const char* label,
    const game::CarSfxSiren* controller,
    const game::CarSfxContainer* owner
)
{
    if (!label || !g_pGame->pPlatform->pMemory->IsReadable(controller, game::CarSfxSiren::Size) || !g_pGame->pPlatform->
        pMemory->IsReadable(owner, game::CarSfxContainer::MinimumReadableSize))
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
        owner->OwnerType(),
        owner->State(),
        controller->PrimaryMixer(),
        controller->ActiveMixer(),
        controller->Owner(),
        controller->ActiveOwner(),
        controller->Voice(),
        controller->CachedMode()
    );
    g_pGame->pPlatform->LogMessage(line);
}

void CSoundSystem::DebugSirenMixer(const game::SirenMixerControls* mixer, const game::AudioVoice* voice)
{
    if (!g_pGame->pPlatform->pMemory->IsReadable(mixer, sizeof(*mixer)))
    {
        return;
    }
    static constexpr std::size_t kLineCapacity = 512;
    char line[kLineCapacity]{};
    if (g_pGame->pPlatform->pMemory->IsReadable(voice, game::AudioVoice::Size))
    {
        wsprintfA(
            line,
            "player siren mixer: primary=%04lX secondary=%04lX " "pitch=%ld auxiliary=%04lX raw=%08lX/%08lX/%08lX "
            "voice: handle=%p primary=%08lX secondary=%08lX " "pitch=%ld distance=%08lX mode=%ld event=%08lX "
            "reference=%08lX auxiliary=%08lX",
            static_cast<DWORD>(mixer->PrimaryVoiceControl()),
            static_cast<DWORD>(mixer->SecondaryVoiceControl()),
            mixer->PitchCents(),
            static_cast<DWORD>(mixer->AuxiliaryVoiceControl()),
            mixer->PackedVoiceControls(),
            mixer->PackedPitchControl(),
            mixer->PackedAuxiliaryControl(),
            voice->Handle(),
            voice->PrimaryControl(),
            voice->SecondaryControl(),
            voice->Pitch(),
            voice->DistanceAttenuation(),
            voice->SirenMode(),
            voice->EventId(),
            voice->ReferenceLevel(),
            voice->AuxiliaryControl()
        );
    }
    else
    {
        wsprintfA(
            line,
            "player siren mixer: primary=%04lX secondary=%04lX " "pitch=%ld auxiliary=%04lX raw=%08lX/%08lX/%08lX "
            "voice unavailable",
            static_cast<DWORD>(mixer->PrimaryVoiceControl()),
            static_cast<DWORD>(mixer->SecondaryVoiceControl()),
            mixer->PitchCents(),
            static_cast<DWORD>(mixer->AuxiliaryVoiceControl()),
            mixer->PackedVoiceControls(),
            mixer->PackedPitchControl(),
            mixer->PackedAuxiliaryControl()
        );
    }
    g_pGame->pPlatform->LogMessage(line);
}

bool CSoundSystem::IsCarSfxSiren(const game::CarSfxComponent* component)
{
    return g_pGame->pPlatform->pMemory->IsReadable(component) && *reinterpret_cast<void* const*>(component) ==
           reinterpret_cast<void*>(g_pGame->pPlatform->pMemory->Rebase(game::address::vtable::CarSfxSiren));
}

game::CarSfxContainer* CSoundSystem::FindPlayerCarSfxContainer(game::VehicleAudioState* audioState)
{
    if (!audioState)
    {
        return nullptr;
    }
    for (void* candidate : m_siren.GetState().m_pRecentContainers)
    {
        auto* container = static_cast<game::CarSfxContainer*>(candidate);
        if (g_pGame->pPlatform->pMemory->IsReadable(container, game::CarSfxContainer::MinimumReadableSize) && container
            ->State() == audioState)
        {
            return container;
        }
    }
    return nullptr;
}

std::uint32_t CSoundSystem::BuildCarSfxComponentKey(int ownerType, int channel, int componentBit)
{
    std::uint32_t key = (static_cast<std::uint32_t>(ownerType) << game::car_sfx_key::ChannelBits) | static_cast<
                            std::uint32_t>(channel);
    key = (key << game::car_sfx_key::ComponentBits) | static_cast<std::uint32_t>(componentBit);
    return key << game::car_sfx_key::ReservedBits;
}

bool CSoundSystem::EnsurePlayerSiren(game::CarSfxContainer* owner, game::VehicleAudioState* audioState)
{
    if (!g_pGame->pPlatform->pMemory->IsReadable(owner, game::CarSfxContainer::MinimumReadableSize) || owner->State() !=
        audioState)
    {
        return false;
    }
    if (IsCarSfxSiren(m_siren.GetState().m_pController) && g_pGame->pPlatform->pMemory->IsReadable(
            m_siren.GetState().m_pOwner,
            game::CarSfxContainer::MinimumReadableSize
        ) && m_siren.GetState().m_pOwner->State() == audioState)
    {
        return true;
    }

    auto* cursor = owner->ActiveComponents();
    game::CarSfxComponent* tail = nullptr;
    for (std::size_t i = 0; cursor && i < kMaximumSfxComponents; ++i)
    {
        if (!g_pGame->pPlatform->pMemory->IsReadable(cursor, game::layout::IntrusiveListLinkSize))
        {
            return false;
        }
        if (IsCarSfxSiren(cursor))
        {
            m_siren.GetState().m_pController = static_cast<game::CarSfxSiren*>(cursor);
            m_siren.GetState().m_pOwner = owner;
            return true;
        }
        tail = cursor;
        cursor = static_cast<game::CarSfxComponent*>(cursor->Next());
    }
    if (cursor)
    {
        return false;
    }

    auto* context = owner->Context();
    if (!g_pGame->pPlatform->pMemory->IsReadable(context, game::CarSfxContext::MinimumReadableSize))
    {
        return false;
    }
    auto* assignDefaultMixersTarget = reinterpret_cast<std::uint8_t*>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::AssignDefaultCarSfxMixers
    ));
    if (!g_pGame->pPlatform->pMemory->IsReadable(
            assignDefaultMixersTarget,
            sizeof(kExpectedAssignDefaultCarSfxMixersPrologue)
        ) || std::memcmp(
            assignDefaultMixersTarget,
            kExpectedAssignDefaultCarSfxMixersPrologue,
            sizeof(kExpectedAssignDefaultCarSfxMixersPrologue)
        ) != 0)
    {
        g_pGame->pPlatform->LogMessage("unsupported speed.exe: CARSFX fallback mixer mismatch");
        return false;
    }
    auto* createSirenTarget = reinterpret_cast<std::uint8_t*>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::CreateCarSfxSiren
    ));
    if (!g_pGame->pPlatform->pMemory->IsReadable(createSirenTarget, sizeof(kExpectedCreateCarSfxSirenPrologue)) ||
        std::memcmp(
            createSirenTarget,
            kExpectedCreateCarSfxSirenPrologue,
            sizeof(kExpectedCreateCarSfxSirenPrologue)
        ) != 0)
    {
        g_pGame->pPlatform->LogMessage("unsupported speed.exe: CARSFX_Siren factory mismatch");
        return false;
    }
    const auto createSiren = reinterpret_cast<CreateCarSfxSirenFn>(createSirenTarget);
    auto* siren = static_cast<game::CarSfxSiren*>(createSiren(0));
    if (!g_pGame->pPlatform->pMemory->IsReadable(siren, game::CarSfxSiren::Size) || !IsCarSfxSiren(siren))
    {
        return false;
    }

    siren->Key() = BuildCarSfxComponentKey(context->OwnerType(), owner->Channel(), game::CarSfxSiren::ComponentBit);
    using BindFn = void(CPA_THISCALL*)(void*, void*);
    const auto bind = g_pGame->pPlatform->pMemory->VirtualFunction<BindFn>(siren, game::slot::CarSfxBind);
    using InitializeFn = void(CPA_THISCALL*)(void*);
    const auto initialize = g_pGame->pPlatform->pMemory->VirtualFunction<InitializeFn>(
        siren,
        game::slot::CarSfxInitialize
    );
    if (!bind || !initialize)
    {
        return false;
    }
    bind(siren, owner);

    siren->Next() = nullptr;
    if (tail)
    {
        tail->Next() = siren;
    }
    else
    {
        owner->ActiveComponents() = siren;
    }
    ++owner->ActiveComponentCount();

    // The normal player mask has no siren route, but the game provides a
    // safe fallback pass for components without explicit mixers. It assigns
    // the same global controls used by native CARSFX and marks them dirty so
    // pause/menu/master-volume changes continue to propagate.
    const auto assignDefaultMixers = reinterpret_cast<AssignDefaultCarSfxMixersFn>(assignDefaultMixersTarget);
    assignDefaultMixers(owner);
    if (!g_pGame->pPlatform->pMemory->IsReadable(siren->PrimaryMixer(), sizeof(m_siren.GetState().m_primaryMixer)) || !
        g_pGame->pPlatform->pMemory->IsReadable(siren->ActiveMixer(), sizeof(m_siren.GetState().m_activeMixer)))
    {
        return false;
    }
    std::memcpy(&m_siren.GetState().m_primaryMixer, siren->PrimaryMixer(), sizeof(m_siren.GetState().m_primaryMixer));
    std::memcpy(&m_siren.GetState().m_activeMixer, siren->ActiveMixer(), sizeof(m_siren.GetState().m_activeMixer));
    m_siren.GetState().m_nBasePitchCents = m_siren.GetState().m_activeMixer.PitchCents();
    m_siren.GetState().m_nPitchCents = m_siren.GetState().m_nBasePitchCents;
    m_siren.GetState().m_activeMixer.SetSirenVolumePercent(PlayerSirenVolumePercent());
    m_siren.GetState().m_bMixerMuted = m_siren.GetState().m_nLiveState == kNativeSirenOff || !g_pGame->pPursuit->
                                       PolicePlayerMode(nullptr, nullptr);
    if (m_siren.GetState().m_bMixerMuted)
    {
        m_siren.GetState().m_activeMixer.SetMuted();
    }
    siren->PrimaryMixer() = &m_siren.GetState().m_primaryMixer;
    siren->ActiveMixer() = &m_siren.GetState().m_activeMixer;
    initialize(siren);

    m_siren.GetState().m_pController = siren;
    m_siren.GetState().m_pOwner = owner;
    if (!m_siren.GetDiagnostics().m_bDeferredCreatedLogged)
    {
        g_pGame->pPlatform->LogMessage("player CARSFX_Siren created with native fallback mixers");
        m_siren.GetDiagnostics().m_bDeferredCreatedLogged = true;
    }
    return true;
}

void CSoundSystem::SubmitPlayerSirenMixer()
{
    auto* siren = m_siren.GetState().m_pController;
    if (!g_pGame->pPlatform->pMemory->IsReadable(siren, game::CarSfxSiren::Size) || !IsCarSfxSiren(siren) || siren->
        ActiveMixer() != &m_siren.GetState().m_activeMixer)
    {
        return;
    }

    // During pause the normal CARSFX frame pass is suspended. Submit one
    // update to the already existing voice so the gain transition is applied
    // immediately. Voice() remains intact, so this cannot create a duplicate.
    using UpdateSoundFn = void(CPA_THISCALL*)(void*);
    const auto updateSound = g_pGame->pPlatform->pMemory->VirtualFunction<UpdateSoundFn>(
        siren,
        game::slot::CarSfxUpdateSound
    );
    if (updateSound)
    {
        updateSound(siren);
    }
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
        m_siren.GetState().m_activeMixer.SetSirenVolumePercent(PlayerSirenVolumePercent());
    }
    m_siren.GetState().m_bMixerMuted = shouldMute;
    SubmitPlayerSirenMixer();
}

int CSoundSystem::PlayerSirenVolumePercent()
{
    if (!g_pGame->pPlatform->Configuration().m_bSirenFollowsGameCarVolume)
    {
        return g_pGame->pPlatform->Configuration().m_nSirenVolumePercent;
    }

    // AOCarVol::OnChange (0x50F320) writes UserProfile +0x64 and
    // publishes its audio block at +0x4C through 0x4AECB0. AudioManager
    // stores that block at +0x24; car volume is the float at block +0x18.
    // The added PlayerCar siren uses a fallback mixer, which has no
    // car-volume input. Read the live setting instead of assuming routing.
    auto** managerSlot = reinterpret_cast<void**>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::global::AudioManager
    ));
    if (!g_pGame->pPlatform->pMemory->IsReadable(managerSlot) || !g_pGame->pPlatform->pMemory->IsReadable(
            *managerSlot,
            game::layout::AudioManagerSettingsExtent
        ))
    {
        return 0;
    }
    void* settings = game::Field<void*>(*managerSlot, game::layout::AudioManagerSettings);
    if (!g_pGame->pPlatform->pMemory->IsReadable(settings, game::layout::AudioSettingsCarVolumeExtent))
    {
        return 0;
    }
    const float volume = game::Field<float>(settings, game::layout::AudioSettingsCarVolume);
    if (!std::isfinite(volume))
    {
        return 0;
    }
    return static_cast<int>(std::clamp(volume, 0.0f, 1.0f) * numeric::PercentScale +
                            numeric::PositiveIntegerRoundingBias);
}

float CSoundSystem::PlayerSirenTimeScale()
{
    auto** clockSlot = reinterpret_cast<game::SimulationClock**>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::global::SimulationClock
    ));
    if (!g_pGame->pPlatform->pMemory->IsReadable(clockSlot) || !*clockSlot || !g_pGame->pPlatform->pMemory->IsReadable(
            *clockSlot,
            game::SimulationClock::MinimumReadableSize
        ))
    {
        return 1.0f;
    }

    return SirenMath::ClampTimeScale((*clockSlot)->TimeScale());
}

bool CSoundSystem::UpdatePlayerSirenPitch()
{
    const float timeScale = PlayerSirenTimeScale();
    const int pitchCents = SirenMath::CalculatePitchCents(m_siren.GetState().m_nBasePitchCents, timeScale);
    if (pitchCents == m_siren.GetState().m_nPitchCents)
    {
        return false;
    }

    m_siren.GetState().m_activeMixer.SetPitchCents(pitchCents);
    m_siren.GetState().m_nPitchCents = m_siren.GetState().m_activeMixer.PitchCents();
    return true;
}
} // namespace cpa::runtime
