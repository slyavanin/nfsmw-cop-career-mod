#pragma once

#include "platform/mw05/types.hpp"

#include "pursuit/backup/backup_state.hpp"
#include "pursuit/cop_manager.hpp"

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
    float BackupCountdownSeconds(native::IPursuit* pursuit) const;
    void AppendBackupCountdownToHudText(char* text, int textCapacity, native::IPursuit* pursuit) const;
    void BeginManagerObservation();
    void CompleteManagerObservation(native::AICopManager* nativeManager);
    int OnPursuitSupportRequest(native::IPursuit* pursuit);
    native::Attrib::Gen::pursuitlevels* GetContingentProfile(native::IPursuit* pursuit) const;
    bool ContingentUsesHeatBudget(native::IPursuit* pursuit) const;
    void ObserveCopRequest(native::IPursuit* pursuit, const char* model);
    void ObserveCopPlacement(native::IPursuit* pursuit, bool placed);

private:
    struct ObservationContext
    {
        native::IPursuit* pursuit = nullptr;
        bool baseline = false;
    };

    ObservationContext RefreshObservationContext();
    void ObserveParticipants(const nfs::IPursuitView& pursuit, bool baseline);
    void LogNativeSpawnResult(const CAICopManager& manager, const nfs::IPursuitView& pursuit);
    BackupState m_backupState;
};
} // namespace cpa::runtime
