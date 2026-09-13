#pragma once

#include "nfs/mw05/types.hpp"

#include "pursuit/backup/types/backup_state.hpp"
#include "nfs/cop_manager.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime
{
using nfs::CAICopManager;

// Owns the backup request countdown, capacity lease and fallback spawn attempts.
class BackupComponent final
{
public:
    BackupComponent() = default;
    BackupComponent(const BackupComponent&) = delete;
    BackupComponent& operator=(const BackupComponent&) = delete;

    void ResetPoliceBackupObservation();
    float BackupCountdownSeconds(native::IPursuit* pursuit, DWORD now) const;
    void AppendBackupCountdownToHudText(char* text, int textCapacity, native::IPursuit* pursuit, DWORD now) const;
    void SynchronizePoliceBackup(native::AICopManager* nativeManager, bool mayDispatchFallback = false);
    int OnPursuitSupportRequest(native::IPursuit* pursuit);
    native::Attrib::Gen::pursuitlevels* GetContingentProfile(native::IPursuit* pursuit) const;
    bool ContingentUsesHeatBudget(native::IPursuit* pursuit) const;

private:
    void BeginBackupCountdown(native::IPursuit* pursuit, int liveUnits, DWORD now);
    void ResetPendingBackupCountdown();
    bool ReleasePoliceBackupCapacityLease();
    bool EnsurePoliceBackupCapacity(const CAICopManager& manager);
    bool DispatchPoliceBackupAtSafeTransform(native::ISimable* targetSimable, int attempt);

    BackupState m_backupState;
};
} // namespace cpa::runtime
