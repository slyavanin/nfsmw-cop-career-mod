#pragma once

#include <windows.h>

namespace cpa::runtime {

struct PursuitState {
    bool m_bBarrierFilterSupported = false;
    // Different native callbacks share these gates through Win32 interlocked APIs.
    volatile LONG m_bPoliceRuntimeActive = 0;
    volatile LONG m_bTransitionCleanupComplete = 1;
    int m_nLastModeGate = -1;
    bool m_bDebugArrestKeyWasDown = false;
};

}  // namespace cpa::runtime
