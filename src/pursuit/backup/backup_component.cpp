#include "pursuit/backup/backup_component.hpp"
#include "nfs/mw05/types.hpp"

#include "pursuit/backup/constants/backup_constants.hpp"
#include "core/code_patch.hpp"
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
    m_backupState.m_bInitialSupportGranted = false;
    m_backupState.m_bBackupSpawnObserved = false;
    m_backupState.m_pPendingBackupPursuit = nullptr;
    m_backupState.m_dwBackupRequestSince = 0;
    m_backupState.m_dwBackupFallbackAttemptAt = 0;
    m_backupState.m_nBackupLiveUnitsAtRequest = 0;
    m_backupState.m_nBackupFallbackAttempts = 0;
}

float BackupComponent::BackupCountdownSeconds(native::IPursuit* pursuit, DWORD now) const
{
    const auto nativePursuit = g_pGame->pAI->GetPursuit(pursuit);
    // IPursuit slot 70 returns a shared state timer (+21Ch). Only state 1
    // identifies a backup countdown; cooldown and initial-chase timers
    // must not be presented as arriving reinforcements.
    if (nativePursuit.GetPursuitStatus() == PursuitStatus::BackupRequested)
    {
        const float remaining = nativePursuit.GetTimeToBackupSpawned();
        if (std::isfinite(remaining) && remaining > 0.0f)
        {
            return remaining;
        }
    }
    // The initial support bridge can have no native wave countdown.
    // Its bounded deadline is a fallback, never a veto on later waves.
    if (!pursuit || m_backupState.m_pPendingBackupPursuit != pursuit || !m_backupState.m_dwBackupRequestSince || !
        g_pGame->pPlatform->Configuration().m_dwBackupArrivalMs)
    {
        return 0.0f;
    }
    const DWORD elapsed = now - m_backupState.m_dwBackupRequestSince;
    if (elapsed >= g_pGame->pPlatform->Configuration().m_dwBackupArrivalMs)
    {
        return 0.0f;
    }
    return static_cast<float>(g_pGame->pPlatform->Configuration().m_dwBackupArrivalMs - elapsed) /
           numeric::MillisecondsPerSecond;
}

void BackupComponent::AppendBackupCountdownToHudText(
    char* text,
    int textCapacity,
    native::IPursuit* pursuit,
    DWORD now
) const
{
    if (!text || textCapacity <= 1)
    {
        return;
    }
    const float remaining = BackupCountdownSeconds(pursuit, now);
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

void BackupComponent::SynchronizePoliceBackup(native::AICopManager* nativeManager, bool mayDispatchFallback)
{
    const auto manager = g_pGame->pAI->GetCopManager(nativeManager);
    if (!g_pGame->pPursuit->PoliceRuntimeHooksActive())
    {
        ResetPoliceBackupObservation();
        ReleasePoliceBackupCapacityLease();
        return;
    }

    if (g_pGame->pRace->PoliceArrestRaceActive())
    {
        EnsurePoliceBackupCapacity(manager);
    }
    else
    {
        ReleasePoliceBackupCapacityLease();
    }
    native::IPursuit* pursuit = g_pGame->pPursuit->Pursuit().NativePursuit();
    if (!g_pGame->pAI->GetPursuit(pursuit).IsValid())
    {
        ResetPoliceBackupObservation();
        return;
    }

    if (m_backupState.m_pBackupPursuit != pursuit)
    {
        m_backupState.m_pBackupPursuit = pursuit;
        m_backupState.m_bInitialSupportGranted = false;
        m_backupState.m_bBackupSpawnObserved = false;
        ResetPendingBackupCountdown();
    }

    const int liveUnits = g_pGame->pAI->GetPursuit(pursuit).GetNumCops();
    const auto roster = manager.GetPoliceVehicleRoster();
    const int managedUnits = roster.IsValid() ? roster.GetCount() : -1;
    const DWORD now = GetTickCount();
    const auto status = g_pGame->pAI->GetPursuit(pursuit).GetPursuitStatus();
    if (!m_backupState.m_bInitialSupportGranted)
    {
        m_backupState.m_bInitialSupportGranted = true;
        if (liveUnits == 1 && status == PursuitStatus::InitialChase)
        {
            BeginBackupCountdown(pursuit, liveUnits, now);
        }
    }
    // The manager's roadblock queue is independent of this mobile unit.
    // Do not consume or cancel a roadblock when a mobile cop joins.
    const bool trackedRequestCompleted = m_backupState.m_pPendingBackupPursuit == pursuit && liveUnits > m_backupState.
                                         m_nBackupLiveUnitsAtRequest;
    if (trackedRequestCompleted || nfs::IsCompletedPursuit(status, g_pGame->pAI->GetPursuit(pursuit).IsPerpBusted()))
    {
        ResetPendingBackupCountdown();
    }
    else if (m_backupState.m_pPendingBackupPursuit == pursuit && mayDispatchFallback && !g_pGame->pAI->
             GetPursuit(pursuit).IsInCooldown() && m_backupState.m_nBackupFallbackAttempts <
             kBackupFallbackMaximumAttempts && static_cast<LONG>(now - m_backupState.m_dwBackupFallbackAttemptAt) >= 0
             && g_pGame->pPlatform->Configuration().m_szBackupFallbackVehicle[0])
    {
        native::ISimable* target = g_pGame->pAI->GetTarget(
            g_pGame->pAI->GetPursuit(pursuit).GetTarget().GetNativeObject()
        ).GetSimable();
        if (target && target == g_pGame->pPlayer->Session().activeTarget)
        {
            const int attempt = m_backupState.m_nBackupFallbackAttempts;
            bool dispatched = DispatchPoliceBackupAtSafeTransform(target, attempt);
            if (!dispatched && attempt == 0 && g_pGame->pPlatform->Hooks().m_pScriptSpawnCop)
            {
                g_pGame->pPlatform->Hooks().m_pScriptSpawnCop(
                    target,
                    g_pGame->pPlatform->Configuration().m_szBackupFallbackVehicle,
                    true,
                    false
                );
                dispatched = true;
            }
            ++m_backupState.m_nBackupFallbackAttempts;
            m_backupState.m_dwBackupFallbackAttemptAt = now + kBackupFallbackRetryMs;
            static constexpr std::size_t kLineCapacity = 288;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "backup arrival fallback: pursuit=%p target=%p vehicle=%s attempt=%ld/%ld serviceDispatched=%ld",
                pursuit,
                target,
                g_pGame->pPlatform->Configuration().m_szBackupFallbackVehicle,
                attempt + 1,
                kBackupFallbackMaximumAttempts,
                dispatched ? 1L : 0L
            );
            g_pGame->pPlatform->LogMessage(line);
        }
    }

    if (liveUnits > 1 || managedUnits > 0)
    {
        if (!m_backupState.m_bBackupSpawnObserved)
        {
            static constexpr std::size_t kLineCapacity = 176;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "native police backup observed: pursuit=%p live=%ld managed=%ld",
                pursuit,
                liveUnits,
                managedUnits
            );
            g_pGame->pPlatform->LogMessage(line);
            m_backupState.m_bBackupSpawnObserved = true;
        }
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

void BackupComponent::BeginBackupCountdown(native::IPursuit* pursuit, int liveUnits, DWORD now)
{
    if (!g_pGame->pAI->GetPursuit(pursuit).IsValid() || m_backupState.m_pPendingBackupPursuit == pursuit)
    {
        return;
    }
    m_backupState.m_pPendingBackupPursuit = pursuit;
    m_backupState.m_dwBackupRequestSince = now;
    m_backupState.m_dwBackupFallbackAttemptAt = now + g_pGame->pPlatform->Configuration().m_dwBackupArrivalMs;
    m_backupState.m_nBackupLiveUnitsAtRequest = liveUnits >= 0 ? liveUnits : 0;
    m_backupState.m_nBackupFallbackAttempts = 0;
}

void BackupComponent::ResetPendingBackupCountdown()
{
    m_backupState.m_pPendingBackupPursuit = nullptr;
    m_backupState.m_dwBackupRequestSince = 0;
    m_backupState.m_dwBackupFallbackAttemptAt = 0;
    m_backupState.m_nBackupLiveUnitsAtRequest = 0;
    m_backupState.m_nBackupFallbackAttempts = 0;
}

bool BackupComponent::ReleasePoliceBackupCapacityLease()
{
    if (!m_backupState.m_pBackupLeaseManager)
    {
        return true;
    }

    const auto manager = g_pGame->pAI->GetCopManager(m_backupState.m_pBackupLeaseManager);
    if (!manager.IsValid())
    {
        m_backupState.m_pBackupLeaseManager = nullptr;
        m_backupState.m_nBackupOriginalMaximum = -1;
        return true;
    }

    const int active = manager.GetActivePoliceCount();
    const int original = m_backupState.m_nBackupOriginalMaximum;
    if (active < 0 || original < 0)
    {
        return false;
    }

    // Never lower the ceiling below AI units that are still attached.
    // Inactive manager updates will retry after those units despawn.
    if (active > original)
    {
        return false;
    }
    if (!manager.SetMaximumPoliceCount(original))
    {
        return false;
    }

    static constexpr std::size_t kLineCapacity = 160;
    char line[kLineCapacity]{};
    wsprintfA(line, "police backup capacity restored: manager=%p maximum=%ld", manager.GetNativeObject(), original);
    g_pGame->pPlatform->LogMessage(line);
    m_backupState.m_pBackupLeaseManager = nullptr;
    m_backupState.m_nBackupOriginalMaximum = -1;
    return true;
}

bool BackupComponent::EnsurePoliceBackupCapacity(const CAICopManager& manager)
{
    if (!manager.IsValid())
    {
        return false;
    }

    native::AICopManager* nativeManager = manager.GetNativeObject();
    if (m_backupState.m_pBackupLeaseManager && m_backupState.m_pBackupLeaseManager != nativeManager)
    {
        if (!ReleasePoliceBackupCapacityLease())
        {
            return false;
        }
    }

    const int maximum = manager.GetMaximumPoliceCount();
    if (maximum < 0)
    {
        return false;
    }
    if (maximum >= kPoliceRaceMinimumAiPolice)
    {
        return true;
    }

    if (!m_backupState.m_pBackupLeaseManager)
    {
        m_backupState.m_pBackupLeaseManager = nativeManager;
        m_backupState.m_nBackupOriginalMaximum = maximum;
    }
    if (!manager.SetMaximumPoliceCount(kPoliceRaceMinimumAiPolice))
    {
        m_backupState.m_pBackupLeaseManager = nullptr;
        m_backupState.m_nBackupOriginalMaximum = -1;
        return false;
    }

    static constexpr std::size_t kLineCapacity = 176;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "police backup capacity leased: manager=%p maximum=%ld->%ld",
        nativeManager,
        maximum,
        kPoliceRaceMinimumAiPolice
    );
    g_pGame->pPlatform->LogMessage(line);
    return true;
}

bool BackupComponent::DispatchPoliceBackupAtSafeTransform(native::ISimable* targetSimable, int attempt)
{
    if (!targetSimable || !g_pGame->pPlatform->Configuration().m_szBackupFallbackVehicle[0])
    {
        return false;
    }

    const IVehicleView targetVehicle = g_pGame->pVehicles->GetSimable(targetSimable).GetVehicle();
    const Vector3* targetPosition = targetVehicle.GetPosition();
    Vector3 heading{};
    if (!targetPosition || !targetVehicle.ComputeHeading(heading))
    {
        return false;
    }

    constexpr float kBehindDistances[] = {70.0f, 100.0f, 130.0f, 55.0f};
    constexpr float kLateralOffsets[] = {0.0f, 4.0f, -4.0f, 0.0f};
    const int variant = std::clamp(
        attempt,
        0,
        static_cast<int>(sizeof(kBehindDistances) / sizeof(kBehindDistances[0])) - 1
    );
    const float behind = kBehindDistances[variant];
    const float lateral = kLateralOffsets[variant];
    Vector3 spawnPosition{
        targetPosition->x - heading.x * behind - heading.z * lateral,
        targetPosition->y,
        targetPosition->z - heading.z * behind + heading.x * lateral
    };

    // This is the exact pair of native calls made by ScriptSpawnCop, but
    // with a collision-free point on the target's current road direction
    // instead of asking the service to materialize a cop on the racer.
    return g_pGame->pAI->pCopSpawn->Enqueue(
        spawnPosition,
        heading,
        g_pGame->pPlatform->Configuration().m_szBackupFallbackVehicle,
        true,
        false
    );
}
} // namespace cpa::runtime
