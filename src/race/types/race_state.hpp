#pragma once

#include <windows.h>

namespace cpa::runtime
{
enum class BossOperationResult
{
    None,
    Arrested,
    Escaped,
    UnitDisabled
};

struct RaceState
{
    int m_nBossOpponentBin = 0;
    bool m_bBossBriefingPending = false;
    BossOperationResult m_eBossResult = BossOperationResult::None;
    bool m_bBossResultShown = false;
    DWORD m_dwBossResultAt = 0;
    bool m_bBossExitFailureLogged = false;

    // GRaceStatus publishes racing mode before the pre-race NIS is finished.
    // Keep the readiness bit latched for the event after the native race timer
    // starts, so pausing a live race does not tear down police activities.
    void* m_pRaceStartEvent = nullptr;
    bool m_bRaceGameplayReady = false;
    bool m_bRaceStartDeferredLogged = false;
    // EShowResults changes frontend packages synchronously. FinalizePoliceRace
    // runs before the native HUD tick, so the transition must be deferred
    // until no code will touch that HUD instance again.
    bool m_bPostRaceResultsPending = false;
    // Survives objective reset while the completed event remains in the
    // world. Late finish-line callbacks must not overwrite police results.
    void* m_pCompletedPoliceRaceEvent = nullptr;
    void* m_pVictoryPhotoEvent = nullptr;
    bool m_bVictoryPhotoSeen = false;
    void* m_pPendingVictoryPlayer = nullptr;
    void* m_pPendingVictoryEvent = nullptr;
    bool m_bVictoryFinishNotified = false;
    bool m_bBossVictoryExitRequested = false;
    DWORD m_dwBossVictoryExitAt = 0;
    bool m_bRaceDefeatMessagePending = false;
    bool m_bRaceDefeatMessageShown = false;
    DWORD m_dwRaceDefeatMessageAt = 0;
};
} // namespace cpa::runtime
