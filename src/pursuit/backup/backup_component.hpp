#pragma once

#include "platform/sdk.hpp"

#include "pursuit/backup/backup_state.hpp"
#include <NFSMODSDK/Game.MW05/Pursuit/CopManager.h>

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace cpa::runtime
{
using nfs::CAICopManager;

// Adapts native contingent policy and observes the game-owned reinforcement lifecycle.
class BackupComponent final
{
public:
    BackupComponent() = default;
    BackupComponent(const BackupComponent&) = delete;
    BackupComponent& operator=(const BackupComponent&) = delete;

    void ResetPoliceBackupObservation();
    float GetBackupCountdownSeconds(native::IPursuit* pursuit) const;
    void BeginManagerObservation();
    void CompleteManagerObservation(native::AICopManager* nativeManager);
    int OnPursuitSupportRequest(native::IPursuit* pursuit);
    native::Attrib::Gen::pursuitlevels* GetContingentProfile(native::IPursuit* pursuit) const;
    bool UsesContingentHeatBudget(native::IPursuit* pursuit) const;
    void ObserveCopRequest(native::IPursuit* pursuit, const char* model);
    void ObserveCopPlacement(native::IPursuit* pursuit, bool placed);

private:
    struct ObservationContext
    {
        native::IPursuit* pursuit = nullptr;
        bool baseline = false;
    };

    ObservationContext RefreshObservationContext();
    void ObserveParticipants(const nfs::IPursuit& pursuit, bool baseline);
    void LogNativeSpawnResult(const CAICopManager& manager, const nfs::IPursuit& pursuit);
    BackupState m_backupState;
};
} // namespace cpa::runtime
