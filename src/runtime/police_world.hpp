#pragma once

#include <windows.h>

namespace cpa
{

// State shared by hooks that execute at different points of the same game
// frame. LONG fields are intentionally compatible with Win32 interlocked APIs.
struct SPoliceWorld
{
    bool m_bBarrierFunctionsSupported = false;
    bool m_bBarriersSuppressed = false;
    bool m_bAbilityPatchesInstalled = false;
    bool m_bAbilityPatchMismatchLogged = false;
    DWORD m_dwNextAbilityPatchAttempt = 0;
    unsigned m_nAbilityPatchAttempts = 0;
    volatile LONG m_bPoliceRuntimeActive = 0;
    volatile LONG m_bTransitionCleanupComplete = 1;
    int m_nLastModeGate = -1;
    bool m_bInsideMinimapTick = false;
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
};

} // namespace cpa
