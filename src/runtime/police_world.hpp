#pragma once

#include <windows.h>

namespace cpa
{

// State shared by hooks that execute at different points of the same game
// frame. LONG fields are intentionally compatible with Win32 interlocked APIs.
struct SPoliceWorld
{
    bool m_bBarrierFilterSupported = false;
    volatile LONG m_bPoliceRuntimeActive = 0;
    volatile LONG m_bTransitionCleanupComplete = 1;
    int m_nLastModeGate = -1;
    bool m_bInsideMinimapTick = false;
    bool m_bDebugArrestKeyWasDown = false;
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
    bool m_bRaceDefeatMessagePending = false;
    bool m_bRaceDefeatMessageShown = false;
    DWORD m_dwRaceDefeatMessageAt = 0;
    // A police race may start with PlayerCar as the only pursuit participant.
    // Keep a reversible lease on the native AICopManager capacity while its
    // support-profile spawner brings real AI units into the chase.
    void* m_pBackupLeaseManager = nullptr;
    int m_nBackupOriginalMaximum = -1;
    void* m_pBackupPursuit = nullptr;
    bool m_bInitialSupportGranted = false;
    bool m_bBackupSpawnObserved = false;
    // A support request remains owned by AICopManager. These fields only
    // measure how long its current request has been pending and arm one
    // stock ScriptSpawnCop fallback if the road-query spawner cannot find a
    // valid location before the advertised arrival deadline.
    void* m_pPendingBackupPursuit = nullptr;
    DWORD m_dwBackupRequestSince = 0;
    DWORD m_dwBackupFallbackAttemptAt = 0;
    int m_nBackupLiveUnitsAtRequest = 0;
    int m_nBackupFallbackAttempts = 0;
    // EAXCop's LostVisual report is valid during a real search, but not while
    // the police-player bridge is atomically handing off targets or retaining
    // a completed arrest outcome.
    DWORD m_dwSuppressLostVisualUntil = 0;
};

} // namespace cpa
