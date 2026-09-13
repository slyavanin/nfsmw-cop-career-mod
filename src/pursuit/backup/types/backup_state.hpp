#pragma once

#include "nfs/mw05/types.hpp"

#include <windows.h>

namespace cpa::runtime
{
struct BackupState
{
    // A police race may start with PlayerCar as the only pursuit participant.
    // Keep a reversible lease on the native AICopManager capacity while its
    // support-profile spawner brings real AI units into the chase.
    native::AICopManager* m_pBackupLeaseManager = nullptr;
    int m_nBackupOriginalMaximum = -1;
    native::IPursuit* m_pBackupPursuit = nullptr;
    bool m_bInitialSupportGranted = false;
    bool m_bBackupSpawnObserved = false;
    // Local initial mobile-unit countdown. Native roadblock requests and
    // later backup waves remain owned by the game.
    native::IPursuit* m_pPendingBackupPursuit = nullptr;
    DWORD m_dwBackupRequestSince = 0;
    DWORD m_dwBackupFallbackAttemptAt = 0;
    int m_nBackupLiveUnitsAtRequest = 0;
    int m_nBackupFallbackAttempts = 0;
};
} // namespace cpa::runtime
