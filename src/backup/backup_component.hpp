#pragma once

#include "nfs/mw05/types.hpp"

#include "backup/types/backup_state.hpp"
#include "nfs/cop_manager.hpp"

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa
{
struct SPoliceConfiguration;
struct SPoliceHookState;
} // namespace cpa

namespace cpa::runtime
{
using nfs::CAICopManager;

class PursuitComponent;
class RaceComponent;

// Owns the backup request countdown, capacity lease and fallback spawn attempts.
class BackupComponent final
{
public:
    BackupComponent(
        void (*log)(const char*),
        const SPoliceConfiguration& config,
        const SPoliceHookState& hooks,
        PursuitComponent& pursuit,
        RaceComponent& race
    );
    BackupComponent(const BackupComponent&) = delete;
    BackupComponent& operator=(const BackupComponent&) = delete;

    void ResetPoliceBackupObservation();
    float BackupCountdownSeconds(native::IPursuit* pursuit, DWORD now) const;
    void AppendBackupCountdownToHudText(char* text, int textCapacity, native::IPursuit* pursuit, DWORD now) const;
    void SynchronizePoliceBackup(native::AICopManager* nativeManager, bool mayDispatchFallback = false);
    int OnPursuitSupportRequest(native::IPursuit* pursuit);

private:
    void BeginBackupCountdown(native::IPursuit* pursuit, int liveUnits, DWORD now);
    void ResetPendingBackupCountdown();
    bool ReleasePoliceBackupCapacityLease();
    bool EnsurePoliceBackupCapacity(const CAICopManager& manager);
    bool DispatchPoliceBackupAtSafeTransform(native::ISimable* targetSimable, int attempt);

    void (*m_log)(const char*);
    const SPoliceConfiguration& m_config;
    const SPoliceHookState& m_hooks;
    PursuitComponent& m_pursuitComponent;
    RaceComponent& m_raceComponent;

    BackupState m_backupState;
};
} // namespace cpa::runtime
