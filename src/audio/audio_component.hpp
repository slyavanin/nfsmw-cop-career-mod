#pragma once

#include "nfs/mw05/types.hpp"

#include "audio/police_siren.hpp"
#include "audio/types/audio_state.hpp"
#include "nfs/interactive_music.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/sound_ai.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa
{
struct SPoliceConfiguration;
struct SPoliceHookState;
struct SoundAiRegistrationUpdate;
} // namespace cpa

namespace cpa::runtime
{
using nfs::CInteractiveMusicFlow;
using nfs::SoundAiFacade;

class HudComponent;
class PursuitComponent;
class RaceComponent;
class TargetingComponent;

// Coordinates police siren, lights, radio and music through native audio adapters.
class AudioComponent final
{
public:
    AudioComponent(
        void (*log)(const char*),
        const SPoliceConfiguration& config,
        const SPoliceHookState& hooks,
        HudComponent& hud,
        PursuitComponent& pursuit,
        RaceComponent& race,
        TargetingComponent& targeting
    );
    AudioComponent(const AudioComponent&) = delete;
    AudioComponent& operator=(const AudioComponent&) = delete;

    CPoliceSiren& Siren()
    {
        return m_siren;
    }

    const CPoliceSiren& Siren() const
    {
        return m_siren;
    }

    CInteractiveMusicFlow& InteractiveMusic()
    {
        return m_interactiveMusic;
    }

    const CInteractiveMusicFlow& InteractiveMusic() const
    {
        return m_interactiveMusic;
    }

    AudioState& State()
    {
        return m_audioState;
    }

    const AudioState& State() const
    {
        return m_audioState;
    }

    void SynchronizePlayerSoundAiRegistration(native::IVehicle* playerVehicle, native::ISimable* playerSimable, bool registrationAllowed);
    void SynchronizePoliceRadioContext();
    void StopPolicePursuitMusic(bool preserveContinuation = false);
    void SynchronizePolicePursuitMusic(native::IVehicle* playerVehicle, bool policeArrestRace);
    void SynchronizePoliceBullhorn(native::IVehicle* playerVehicle, DWORD now);
    void SynchronizeSuspectObservations(DWORD now);
    void OnSoundAiSyncPursuit(void* soundAi);
    void OnSoundAiUpdateVoiceActors(void* soundAi);
    void OnSoundAiUpdatePoliceVehicles(void* soundAi);
    void OnMusicFlowSetControl(void* musicFlow, const void* message);
    void OnMusicFlowStopInteractive(void* musicFlow);
    void OnMusicFlowStartLicensed(void* musicFlow, std::uint32_t eventId);
    void OnEaxCopLostVisual(void* eaxCop);
    void UpdatePlayerPoliceLights(native::IVehicle* playerVehicle, bool active);
    bool PolicePlayerEmergencyEquipmentActive();
    bool IsGameAudioPaused();
    void UpdatePlayerSirenMixer();
    void OnSetSoundControlFlag(int enabled, int flagIndex, int source);
    void UpdatePoliceSirenBackingState();
    bool OnBuildVehicleAudioSnapshot(
        game::ActiveVehicleAudioComponent* component,
        game::VehicleAudioSnapshot* snapshot
    );
    void OnInitializeCarSfxContainer(void* self, std::uint32_t componentMask);
    void OnCarSfxSirenBind(void* self, void* owner);

private:
    void DebugAudioState(const char* owner, const game::VehicleAudioState* state);
    void DebugSirenController(
        const char* label,
        const game::CarSfxSiren* controller,
        const game::CarSfxContainer* owner
    );
    void DebugSirenMixer(const game::SirenMixerControls* mixer, const game::AudioVoice* voice);
    void LogPlayerSoundAiRegistration(const SoundAiRegistrationUpdate& update, int rosterBefore, int rosterAfter);
    bool PlayerHasPursuitSight(native::IPursuit* pursuit);
    void SynchronizePlayerSpeechContext(void* soundAi);
    bool IsCarSfxSiren(const game::CarSfxComponent* component);
    game::CarSfxContainer* FindPlayerCarSfxContainer(game::VehicleAudioState* audioState);
    std::uint32_t BuildCarSfxComponentKey(int ownerType, int channel, int componentBit);
    bool EnsurePlayerSiren(game::CarSfxContainer* owner, game::VehicleAudioState* audioState);
    void SubmitPlayerSirenMixer();
    void SetPlayerSirenMixerMuted(bool shouldMute);
    int PlayerSirenVolumePercent();
    float PlayerSirenTimeScale();
    bool UpdatePlayerSirenPitch();

    void (*m_log)(const char*);
    const SPoliceConfiguration& m_config;
    const SPoliceHookState& m_hooks;
    HudComponent& m_hudComponent;
    PursuitComponent& m_pursuitComponent;
    RaceComponent& m_raceComponent;
    TargetingComponent& m_targetingComponent;

    CPoliceSiren m_siren;
    SoundAiFacade m_soundAi;
    CInteractiveMusicFlow m_interactiveMusic;
    AudioState m_audioState;
};
} // namespace cpa::runtime
