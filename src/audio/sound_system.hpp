#pragma once
#include "ui/frontend/frontend_listener.hpp"
#include "player/player_listener.hpp"
#include "platform/sdk.hpp"

namespace game
{
class CARSFX_Container;
class CARSFX_Siren;
} // namespace game

#include "audio/music/police_pursuit_music.hpp"
#include "audio/speech/police_radio_controller.hpp"
#include "audio/speech/police_suspect_observation_controller.hpp"
#include "audio/speech/police_bullhorn_controller.hpp"
#include "audio/speech/police_unit_sound_registration.hpp"
#include <NFSMODSDK/Game.MW05/Audio/VehicleAudio.h>

#include "audio/police_siren.hpp"
#include "audio/audio_state.hpp"
#include "audio/music/interactive_music.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Audio/SoundAI.h>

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
// Coordinates police siren, lights, radio and music through native audio adapters.
class CSoundSystem final : public IFrontendListener,
public IPolicePlayerListener
{
    nfs::SoundAiFacade m_soundAI;
    nfs::CInteractiveMusicFlow m_interactiveMusic;
    PoliceRadioController m_radio{m_soundAI};
    CPoliceSuspectObservationController m_suspectObservations;
    native::IPursuit* m_bullhornFailure = nullptr;
    PoliceBullhornController m_bullhorn{m_soundAI};
    CPolicePursuitMusic m_pursuitMusic;
    PoliceUnitSoundRegistration m_playerVoice{m_soundAI};

public:
    nfs::SoundAiFacade* const pSpeech = &m_soundAI;
    nfs::CInteractiveMusicFlow* const pMusic = &m_interactiveMusic;

    PoliceRadioController& GetRadio()
    {
        return m_radio;
    }

    PoliceBullhornController& GetBullhorn()
    {
        return m_bullhorn;
    }

    CPolicePursuitMusic& GetPursuitMusic()
    {
        return m_pursuitMusic;
    }

    PoliceUnitSoundRegistration& GetPlayerVoice()
    {
        return m_playerVoice;
    }

    void ResetSuspectObservations()
    {
        m_suspectObservations.Reset();
    }
    void ClearBullhornDiagnostic()
    {
        m_bullhornFailure = nullptr;
    }

    nfs::ActiveVehicleAudioList GetVehicleAudio() const;
    CSoundSystem() = default;

    void SuppressLostVisualUntil(DWORD until)
    {
        GetState().m_dwSuppressLostVisualUntil = until;
    }

    CSoundSystem(const CSoundSystem&) = delete;
    CSoundSystem& operator=(const CSoundSystem&) = delete;

    CPoliceSiren& GetSiren()
    {
        return m_siren;
    }

    const CPoliceSiren& GetSiren() const
    {
        return m_siren;
    }

    AudioState& GetState()
    {
        return m_audioState;
    }

    const AudioState& GetState() const
    {
        return m_audioState;
    }

    void SynchronizePlayerSoundAiRegistration(
        native::IVehicle* playerVehicle,
        native::ISimable* playerSimable,
        bool registrationAllowed
    );
    void SynchronizePoliceRadioContext();

    void ResetRadioDiagnostics()
    {
        m_radioDiagnostics = {};
    }

    void StopPolicePursuitMusic(bool preserveContinuation = false);
    void SynchronizePolicePursuitMusic(native::IVehicle* playerVehicle, bool policeArrestRace);
    void SynchronizePoliceBullhorn(native::IVehicle* playerVehicle, DWORD now);
    void SynchronizeSuspectObservations(DWORD now);
    void OnSoundAiSyncPursuit(native::SoundAI* soundAi);
    void OnSoundAiUpdateVoiceActors(native::SoundAI* soundAi);
    void OnSoundAiUpdatePoliceVehicles(native::SoundAI* soundAi);
    void OnMusicFlowSetControl(native::MusicFlow* musicFlow, const void* message);
    void OnMusicFlowStopInteractive(native::MusicFlow* musicFlow);
    void OnMusicFlowStartLicensed(native::MusicFlow* musicFlow, std::uint32_t eventId);
    void OnEaxCopLostVisual(native::EAXCop* eaxCop);
    void UpdatePlayerPoliceLights(native::IVehicle* playerVehicle, bool active);
    bool IsPolicePlayerEmergencyEquipmentActive();
    bool IsGameAudioPaused();
    void UpdatePlayerSirenMixer();
    void OnServiceFrontendOpening() override;

    void OnPolicePlayerDetached() override
    {
        m_siren.GetDiagnostics().m_bControllerDumped = false;
    }

    void OnSetSoundControlFlag(int enabled, int flagIndex, int source);
    void UpdatePoliceSirenBackingState();
    bool OnBuildVehicleAudioSnapshot(
        mw05::ActiveVehicleAudioComponent* component,
        mw05::VehicleAudioSnapshot* snapshot
    );
    void OnInitializeCarSfxContainer(mw05::CARSFX_Container* self, std::uint32_t componentMask);
    void OnCarSfxSirenBind(mw05::CARSFX_Siren* self, mw05::CARSFX_Container* owner);

private:
    struct RadioContext;

    struct RadioDiagnostics
    {
        native::IPursuit* m_pRadioPromotedPursuit = nullptr;
        void* m_pRadioPromotionFailure = nullptr;
    } m_radioDiagnostics;

    RadioContext CaptureRadioContext();
    PoliceRadioStateUpdate PrepareRadioContext(const RadioContext& context);
    PoliceRadioPromotion PromoteRadioContext(const RadioContext& context);
    void ScheduleRadioReports(const RadioContext& context, const PoliceRadioStateUpdate& update, bool contextReady);
    void LogRadioPromotion(const PoliceRadioPromotion& promotion);
    void DispatchRadioRegainVisual(
        const RadioContext& context,
        const PoliceRadioStateUpdate& update,
        const PoliceRadioPromotion& promotion
    );
    void LogRadioUpdate(const RadioContext& context, const PoliceRadioStateUpdate& update);
    void PrepareAudioPauseTransition(int enabled, int flagIndex);
    void CompleteAudioPauseTransition(int enabled, int flagIndex);
    int CalculateDesiredSirenMode();
    void ApplySirenMode(int desiredMode);
    void BindPlayerSirenAudio(native::ISimable* playerSimable);
    void LogDebugAudioState(const char* owner, const mw05::VehicleAudioState* state);
    void LogDebugSirenController(
        const char* label,
        const mw05::CARSFX_Siren* controller,
        const mw05::CARSFX_Container* owner
    );
    void LogDebugSirenMixer(const mw05::SirenMixerControls* mixer, const mw05::AudioVoice* voice);
    void LogPlayerSoundAiRegistration(const SoundAiRegistrationUpdate& update, int rosterBefore, int rosterAfter);
    bool HasPlayerPursuitSight(native::IPursuit* pursuit);
    bool SynchronizePlayerSpeechContext(native::SoundAI* soundAi);
    bool EnsurePlayerSiren(mw05::CARSFX_Container* owner, mw05::VehicleAudioState* audioState);
    void SubmitPlayerSirenMixer();
    void SetPlayerSirenMixerMuted(bool shouldMute);
    int GetPlayerSirenVolumePercent();
    float GetPlayerSirenTimeScale();
    bool UpdatePlayerSirenPitch();

    CPoliceSiren m_siren;
    AudioState m_audioState;
};
} // namespace cpa::runtime
