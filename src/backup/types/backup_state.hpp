#pragma once

#include <windows.h>

namespace cpa::runtime {

struct BackupState {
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
};

}  // namespace cpa::runtime
