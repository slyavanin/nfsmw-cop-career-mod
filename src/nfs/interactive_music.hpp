#pragma once

#include "audio/police_pursuit_music.hpp"
#include "nfs/sound_ai.hpp"

namespace cpa::nfs
{

struct SInteractiveMusicFlowUpdate
{
    void* m_pSoundAi = nullptr;
    void* m_pPursuit = nullptr;
    void* m_pMusicFlow = nullptr;
    int m_nPreviousState = -1;
    int m_nState = -1;
    int m_nPreviousMusicMode = -1;
    int m_nMusicMode = -1;
    bool m_bAttempted = false;
    bool m_bPublished = false;
    bool m_bReleased = false;
    bool m_bMusicStartAttempted = false;
    bool m_bMusicStarted = false;
    bool m_bMusicStopped = false;
};

// Adapter to the stock interactive score. MusicFlow polls the global
// Speech::SoundAI pursuit context directly; publishing that context lets the
// game perform its own stem transitions, volume ducking, pause and time-scale
// handling instead of mixing a second user-space music channel.
class CInteractiveMusicFlow final
{
public:
    SInteractiveMusicFlowUpdate Synchronize(
        void* pSoundAiActivity,
        const SPolicePursuitMusicUpdate& update);
    SInteractiveMusicFlowUpdate Release(
        void* pSoundAiActivity);
    void Reset();

private:
    void* ResolveMusicFlow();
    bool IsSupportedMusicFlow(void* pMusicFlow) const;
    void StartInteractiveScore(
        SInteractiveMusicFlowUpdate& update);
    void StopInteractiveScore(
        SInteractiveMusicFlowUpdate& update);

    SoundAiFacade m_soundAi;
    void* m_pPublishedSoundAi = nullptr;
    void* m_pPublishedPursuit = nullptr;
    void* m_pMusicFlow = nullptr;
};

} // namespace cpa::nfs
