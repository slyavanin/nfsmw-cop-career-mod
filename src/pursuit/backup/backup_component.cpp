#include "pursuit/backup/backup_component.hpp"
#include "nfs/mw05/types.hpp"

#include "core/game_memory.hpp"
#include "core/constants/numeric_constants.hpp"
#include "core/vector3.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "nfs/cop_manager.hpp"
#include "game/game.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/pursuit_system.hpp"
#include "race/race_system.hpp"
#include "runtime/types/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace cpa::runtime
{
using nfs::CAICopManager;
using nfs::IPursuitView;
using nfs::ISimableView;
using nfs::IVehicleView;
using nfs::PursuitStatus;

using namespace cpa::hooks;

native::Attrib::Gen::pursuitlevels* BackupComponent::GetContingentProfile(native::IPursuit* pursuit) const
{
    const IPursuitView view(pursuit);
    if (g_pGame->pPursuit->PoliceRuntimeHooksActive() && view.IsValid() && !view.IsPlayerPursuit())
    {
        // A missing target profile must not borrow another racer's Heat.
        return view.GetPursuitLevelAttrib();
    }
    using Function = native::Attrib::Gen::pursuitlevels*(CPA_CDECL*)();
    return reinterpret_cast<Function>(GameMemory::Rebase(game::address::function::SelectGlobalPursuitLevelAttrib))();
}

bool BackupComponent::ContingentUsesHeatBudget(native::IPursuit* pursuit) const
{
    const IPursuitView view(pursuit);
    // Only this contingent callsite uses the extended budget. The native
    // IsPlayerPursuit vtable and all offender/control paths remain intact.
    return view.IsPlayerPursuit() ||
           (g_pGame->pPursuit->PoliceRuntimeHooksActive() && view.IsValid() && view.GetPursuitLevelAttrib());
}

void BackupComponent::ResetPoliceBackupObservation()
{
    m_backupState.m_pBackupPursuit = nullptr;
    m_backupState.m_bBackupSpawnObserved = false;
}

float BackupComponent::BackupCountdownSeconds(native::IPursuit* pursuit) const
{
    const IPursuitView view(pursuit);
    if (!view.IsValid() || view.IsPerpBusted() || view.GetPursuitStatus() != PursuitStatus::BackupRequested)
    {
        return 0.0f;
    }
    const float remaining = view.GetTimeToBackupSpawned();
    return std::isfinite(remaining) && remaining > 0.0f ? remaining : 0.0f;
}

void BackupComponent::AppendBackupCountdownToHudText(
    char* text,
    int textCapacity,
    native::IPursuit* pursuit
) const
{
    if (!text || textCapacity <= 1)
    {
        return;
    }
    const float remaining = BackupCountdownSeconds(pursuit);
    if (!std::isfinite(remaining) || remaining <= 0.0f)
    {
        return;
    }

    static constexpr std::size_t kSuffixCapacity = 24;
    char suffix[kSuffixCapacity]{};
    wsprintfA(suffix, " - BACKUP %lds", static_cast<LONG>(std::ceil(remaining)));
    const int length = lstrlenA(text);
    if (length >= textCapacity - 1)
    {
        return;
    }
    lstrcpynA(text + length, suffix, textCapacity - length);
}

void BackupComponent::SynchronizePoliceBackup(native::AICopManager* nativeManager, bool afterNativeUpdate)
{
    if (!g_pGame->pPursuit->PoliceRuntimeHooksActive())
    {
        ResetPoliceBackupObservation();
        return;
    }
    if (!afterNativeUpdate)
    {
        return;
    }
    native::IPursuit* pursuit = g_pGame->pPursuit->Pursuit().NativePursuit();
    if (!IPursuitView(pursuit).IsValid())
    {
        ResetPoliceBackupObservation();
        return;
    }
    if (m_backupState.m_pBackupPursuit != pursuit)
    {
        ResetPoliceBackupObservation();
        m_backupState.m_pBackupPursuit = pursuit;
    }
    const auto roster = CAICopManager(nativeManager).GetPoliceVehicleRoster();
    const int liveUnits = IPursuitView(pursuit).GetNumCops();
    const int managedUnits = roster.IsValid() ? roster.GetCount() : -1;
    if (!m_backupState.m_bBackupSpawnObserved && (liveUnits > 1 || managedUnits > 0))
    {
        char line[176]{};
        wsprintfA(line, "native police backup observed: pursuit=%p live=%ld managed=%ld",
                  pursuit, liveUnits, managedUnits);
        g_pGame->pPlatform->LogMessage(line);
        m_backupState.m_bBackupSpawnObserved = true;
    }
}

int BackupComponent::OnPursuitSupportRequest(native::IPursuit* pursuit)
{
    // This hook is IPursuit::RequestRoadBlock, not the mobile support queue.
    // Never synthesize a roadblock to seed the first reinforcement.
    return g_pGame->pPlatform->Hooks().m_pPursuitSupportRequest
               ? g_pGame->pPlatform->Hooks().m_pPursuitSupportRequest(pursuit)
               : 0;
}

} // namespace cpa::runtime
