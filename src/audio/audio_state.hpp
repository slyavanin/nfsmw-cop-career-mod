#pragma once

#include "platform/mw05/types.hpp"

#include <windows.h>

namespace cpa::runtime
{
struct AudioState
{
    // EAXCop's LostVisual report is valid during a real search, but not while
    // the police-player bridge is atomically handing off targets or retaining
    // a completed arrest outcome.
    DWORD m_dwSuppressLostVisualUntil = 0;
    native::IPursuit* m_pLocationPursuit = nullptr;
    DWORD m_dwNextLocationReport = 0;
    native::IPursuit* m_pLostVisualPursuit = nullptr;
    DWORD m_dwNextLostVisualAttempt = 0;
    bool m_bLostVisualQueued = false;
};
} // namespace cpa::runtime
