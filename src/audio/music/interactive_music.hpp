#pragma once
#include "platform/mw05/types.hpp"


#include "audio/music/pursuit_music_request.hpp"
#include "platform/calling_conventions.hpp"
#include "audio/speech/sound_ai.hpp"

namespace cpa::nfs
{
struct SInteractiveMusicFlowUpdate
{
    native::SoundAI* m_pSoundAi = nullptr;
    native::IPursuit* m_pPursuit = nullptr;
    native::MusicFlow* m_pMusicFlow = nullptr;
    int m_nPreviousState = -1;
    int m_nState = -1;
    int m_nPreviousFocus = -1;
    int m_nFocus = -1;
    int m_nPreviousMusicMode = -1;
    int m_nMusicMode = -1;
    bool m_bAttempted = false;
    bool m_bPublished = false;
    bool m_bReleased = false;
    bool m_bMusicStartAttempted = false;
    bool m_bRaceOperation = false;
    bool m_bRaceMusicFallback = false;
    bool m_bAudioGateAcquired = false;
    bool m_bAudioGateHeld = false;
    bool m_bAudioGateReleased = false;
    bool m_bMusicAudible = false;
    bool m_bRaceMusicRestored = false;
    bool m_bMusicStarted = false;
    bool m_bMusicStopped = false;
    bool m_bControlPublished = false;
    bool m_bControlWasOverridden = false;
    bool m_bPursuitContextRestored = false;
    int m_nControl = -1;
    int m_nPreviousControl = -1;
    int m_nAppliedControl = -1;
    int m_nMusicSlotState = -1;
    std::uint32_t m_nCurrentMusicEvent = 0;
    std::uint32_t m_nRestoredRaceEvent = 0;
};

// Adapter to the stock interactive score. MusicFlow polls the global
// Speech::SoundAI pursuit context directly; publishing that context lets the
// game perform its own stem transitions, volume ducking, pause and time-scale
// handling instead of mixing a second user-space music channel.
class CInteractiveMusicFlow final
{
public:
    using StopInteractiveMusicFn = void(CPA_THISCALL*)(native::MusicFlow*);
    void SetStopInteractiveOriginal(StopInteractiveMusicFn original);
    SInteractiveMusicFlowUpdate Synchronize(
        native::IActivity* pSoundAiActivity,
        const contracts::PursuitMusicRequest& update
    );
    SInteractiveMusicFlowUpdate Release(native::IActivity* pSoundAiActivity);
    bool OverridePursuitControl(
        native::MusicFlow* pMusicFlow,
        const void* pMessage,
        void* pOutputMessage,
        std::size_t nOutputSize
    ) const;
    bool ShouldHoldInteractiveScore(native::MusicFlow* pMusicFlow) const;
    void Reset();

private:
    native::MusicFlow* ResolveMusicFlow();
    bool IsSupportedMusicFlow(native::MusicFlow* pMusicFlow) const;
    void StartInteractiveScore(SInteractiveMusicFlowUpdate& update);
    void StopInteractiveScore(SInteractiveMusicFlowUpdate& update);
    void PublishPursuitControl(const contracts::PursuitMusicRequest& source, SInteractiveMusicFlowUpdate& update);
    int GetCurrentSlotState(native::MusicFlow* pMusicFlow) const;
    bool IsAudibleSlotState(int nState) const;
    void RestoreRaceScore(SInteractiveMusicFlowUpdate& update);
    void ResetRaceFallback();
    bool AcquirePursuitAudioGate(SInteractiveMusicFlowUpdate& update);
    void ReleasePursuitAudioGate(SInteractiveMusicFlowUpdate* pUpdate = nullptr);

    StopInteractiveMusicFn m_pStopInteractiveOriginal = nullptr;
    native::SoundAI* m_pPublishedSoundAi = nullptr;
    native::IPursuit* m_pPublishedPursuit = nullptr;
    native::MusicFlow* m_pMusicFlow = nullptr;
    native::IPursuit* m_pRaceFallbackPursuit = nullptr;
    std::uint32_t m_nRaceMusicEvent = 0;
    std::uint32_t m_dwRaceFallbackStartedAt = 0;
    bool m_bRaceFallbackUnavailable = false;
    bool m_bRaceInteractiveConfirmed = false;
    bool m_bPursuitScoreOwned = false;
    bool m_bPreviousRaceWorld = false;
    bool m_bScoreRestartPending = false;
    native::MusicContext* m_pPursuitAudioContext = nullptr;
    int m_nPursuitAudioGatePrevious = 0;
    int m_nLastRequestedControl = -1;
    std::uintptr_t m_nMusicFlowDiscoveryCursor = 0;
    std::uint32_t m_dwNextMusicFlowDiscoverySweep = 0;
};
} // namespace cpa::nfs
