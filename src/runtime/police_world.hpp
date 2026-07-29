#pragma once

#include <windows.h>
#include <cstdint>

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
    bool m_bWasPoliceMode = false;
    bool m_bPoliceRaceWasActive = false;
    std::uint32_t m_nGeneration = 0;
    volatile LONG m_bPoliceRuntimeActive = 0;
    volatile LONG m_bTransitionCleanupComplete = 1;
    int m_nLastModeGate = -1;
    bool m_bInsideMinimapTick = false;
    // EShowResults changes frontend packages synchronously. FinalizePoliceRace
    // runs before the native HUD tick, so the transition must be deferred
    // until no code will touch that HUD instance again.
    bool m_bPostRaceResultsPending = false;
};

} // namespace cpa
