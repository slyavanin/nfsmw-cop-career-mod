#include "runtime/police_runtime.hpp"
#include "core/numeric_constants.hpp"

#include <cstddef>
#include "nfs/cop_spawn_service.hpp"
#include "runtime/runtime_constants.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace cpa::runtime {

using namespace cpa::hooks;

void PoliceRuntime::ResetPoliceBackupObservation() {
    m_world.m_pBackupPursuit = nullptr;
    m_world.m_bInitialSupportGranted = false;
    m_world.m_bBackupSpawnObserved = false;
    m_world.m_pPendingBackupPursuit = nullptr;
    m_world.m_dwBackupRequestSince = 0;
    m_world.m_dwBackupFallbackAttemptAt = 0;
    m_world.m_nBackupLiveUnitsAtRequest = 0;
    m_world.m_nBackupFallbackAttempts = 0;
}

void PoliceRuntime::BeginBackupCountdown(
        void* pursuit, int liveUnits, DWORD now) {
    if (!IPursuitView(pursuit).IsValid() ||
        m_world.m_pPendingBackupPursuit == pursuit) {
        return;
    }
    m_world.m_pPendingBackupPursuit = pursuit;
    m_world.m_dwBackupRequestSince = now;
    m_world.m_dwBackupFallbackAttemptAt =
        now + m_config.m_dwBackupArrivalMs;
    m_world.m_nBackupLiveUnitsAtRequest =
        liveUnits >= 0 ? liveUnits : 0;
    m_world.m_nBackupFallbackAttempts = 0;
}

void PoliceRuntime::ResetPendingBackupCountdown() {
    m_world.m_pPendingBackupPursuit = nullptr;
    m_world.m_dwBackupRequestSince = 0;
    m_world.m_dwBackupFallbackAttemptAt = 0;
    m_world.m_nBackupLiveUnitsAtRequest = 0;
    m_world.m_nBackupFallbackAttempts = 0;
}

float PoliceRuntime::BackupCountdownSeconds(
        void* pursuit, DWORD now) const {
    const IPursuitView nativePursuit(pursuit);
    // IPursuit slot 70 returns a shared state timer (+21Ch). Only state 1
    // identifies a backup countdown; cooldown and initial-chase timers
    // must not be presented as arriving reinforcements.
    if (nativePursuit.GetPursuitStatus() == PursuitStatus::BackupRequested) {
        const float remaining = nativePursuit.GetTimeToBackupSpawned();
        if (std::isfinite(remaining) && remaining > 0.0f) {
            return remaining;
        }
    }
    // The initial support bridge can have no native wave countdown.
    // Its bounded deadline is a fallback, never a veto on later waves.
    if (!pursuit ||
        m_world.m_pPendingBackupPursuit != pursuit ||
        !m_world.m_dwBackupRequestSince ||
        !m_config.m_dwBackupArrivalMs) {
        return 0.0f;
    }
    const DWORD elapsed = static_cast<DWORD>(
        now - m_world.m_dwBackupRequestSince);
    if (elapsed >= m_config.m_dwBackupArrivalMs) {
        return 0.0f;
    }
    return static_cast<float>(
        m_config.m_dwBackupArrivalMs - elapsed) /
        cpa::numeric::MillisecondsPerSecond;
}

void PoliceRuntime::AppendBackupCountdownToHudText(
        char* text, int textCapacity,
        void* pursuit, DWORD now) const {
    if (!text || textCapacity <= 1) return;
    const float remaining =
        BackupCountdownSeconds(pursuit, now);
    if (!std::isfinite(remaining) || remaining <= 0.0f) {
        return;
    }

    static constexpr std::size_t kSuffixCapacity = 24;
    char suffix[kSuffixCapacity]{};
    wsprintfA(
        suffix,
        " - BACKUP %lds",
        static_cast<LONG>(std::ceil(remaining)));
    const int length = lstrlenA(text);
    if (length >= textCapacity - 1) return;
    lstrcpynA(
        text + length,
        suffix,
        textCapacity - length);
}

bool PoliceRuntime::ReleasePoliceBackupCapacityLease() {
    if (!m_world.m_pBackupLeaseManager) {
        return true;
    }

    const CAICopManager manager(
        m_world.m_pBackupLeaseManager);
    if (!manager.IsValid()) {
        m_world.m_pBackupLeaseManager = nullptr;
        m_world.m_nBackupOriginalMaximum = -1;
        return true;
    }

    const int active = manager.GetActivePoliceCount();
    const int original =
        m_world.m_nBackupOriginalMaximum;
    if (active < 0 || original < 0) {
        return false;
    }

    // Never lower the ceiling below AI units that are still attached.
    // Inactive manager updates will retry after those units despawn.
    if (active > original) {
        return false;
    }
    if (!manager.SetMaximumPoliceCount(original)) {
        return false;
    }

    static constexpr std::size_t kLineCapacity = 160;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "police backup capacity restored: manager=%p maximum=%ld",
        manager.GetNativeObject(), original);
    DebugWrite(line);
    m_world.m_pBackupLeaseManager = nullptr;
    m_world.m_nBackupOriginalMaximum = -1;
    return true;
}

bool PoliceRuntime::EnsurePoliceBackupCapacity(
        const CAICopManager& manager) {
    if (!manager.IsValid()) {
        return false;
    }

    void* nativeManager = manager.GetNativeObject();
    if (m_world.m_pBackupLeaseManager &&
        m_world.m_pBackupLeaseManager != nativeManager) {
        if (!ReleasePoliceBackupCapacityLease()) {
            return false;
        }
    }

    const int maximum = manager.GetMaximumPoliceCount();
    if (maximum < 0) {
        return false;
    }
    if (maximum >= kPoliceRaceMinimumAiPolice) {
        return true;
    }

    if (!m_world.m_pBackupLeaseManager) {
        m_world.m_pBackupLeaseManager = nativeManager;
        m_world.m_nBackupOriginalMaximum = maximum;
    }
    if (!manager.SetMaximumPoliceCount(
            kPoliceRaceMinimumAiPolice)) {
        m_world.m_pBackupLeaseManager = nullptr;
        m_world.m_nBackupOriginalMaximum = -1;
        return false;
    }

    static constexpr std::size_t kLineCapacity = 176;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "police backup capacity leased: manager=%p maximum=%ld->%ld",
        nativeManager, maximum,
        kPoliceRaceMinimumAiPolice);
    DebugWrite(line);
    return true;
}

bool PoliceRuntime::DispatchPoliceBackupAtSafeTransform(
        void* targetSimable, int attempt) {
    if (!targetSimable ||
        !m_config.m_szBackupFallbackVehicle[0]) {
        return false;
    }

    const IVehicleView targetVehicle =
        ISimableView(targetSimable).GetVehicle();
    const Vector3* targetPosition =
        targetVehicle.GetPosition();
    Vector3 heading{};
    if (!targetPosition ||
        !targetVehicle.ComputeHeading(heading)) {
        return false;
    }

    constexpr float kBehindDistances[] = {
        70.0f, 100.0f, 130.0f, 55.0f};
    constexpr float kLateralOffsets[] = {
        0.0f, 4.0f, -4.0f, 0.0f};
    const int variant = std::clamp(
        attempt, 0,
        static_cast<int>(
            sizeof(kBehindDistances) /
            sizeof(kBehindDistances[0])) - 1);
    const float behind = kBehindDistances[variant];
    const float lateral = kLateralOffsets[variant];
    Vector3 spawnPosition{
        targetPosition->x - heading.x * behind -
            heading.z * lateral,
        targetPosition->y,
        targetPosition->z - heading.z * behind +
            heading.x * lateral};

    // This is the exact pair of native calls made by ScriptSpawnCop, but
    // with a collision-free point on the target's current road direction
    // instead of asking the service to materialize a cop on the racer.
    return nfs::CopSpawnService::Enqueue(spawnPosition, heading,
        m_config.m_szBackupFallbackVehicle, true, false);
}

void PoliceRuntime::SynchronizePoliceBackup(
        void* nativeManager,
        bool mayDispatchFallback) {
    const CAICopManager manager(nativeManager);
    if (!PoliceRuntimeHooksActive()) {
        ResetPoliceBackupObservation();
        ReleasePoliceBackupCapacityLease();
        return;
    }

    if (PoliceArrestRaceActive()) {
        EnsurePoliceBackupCapacity(manager);
    } else {
        ReleasePoliceBackupCapacityLease();
    }
    void* pursuit = m_pursuit.NativePursuit();
    if (!IPursuitView(pursuit).IsValid()) {
        ResetPoliceBackupObservation();
        return;
    }

    if (m_world.m_pBackupPursuit != pursuit) {
        m_world.m_pBackupPursuit = pursuit;
        m_world.m_bInitialSupportGranted = false;
        m_world.m_bBackupSpawnObserved = false;
        ResetPendingBackupCountdown();
    }

    const int liveUnits = IPursuitView(pursuit).GetNumCops();
    const auto roster = manager.GetPoliceVehicleRoster();
    const int managedUnits = roster.IsValid()
        ? roster.GetCount()
        : -1;
    const int supportRequest =
        manager.GetSupportRequestCount();
    const bool requestPending =
        supportRequest > 0 &&
        manager.GetSupportRequestPursuit() == pursuit;
    const DWORD now = GetTickCount();

    if (requestPending &&
        m_world.m_pPendingBackupPursuit != pursuit) {
        BeginBackupCountdown(
            pursuit, liveUnits, now);
    }

    const bool trackedRequestCompleted =
        m_world.m_pPendingBackupPursuit == pursuit &&
        liveUnits >
            m_world.m_nBackupLiveUnitsAtRequest;
    if (trackedRequestCompleted &&
        requestPending &&
        m_world.m_nBackupFallbackAttempts > 0 &&
        manager.ClearSupportRequestIf(pursuit)) {
        DebugWrite(
            "scripted backup joined pursuit; cleared its superseded native request");
    }

    if (trackedRequestCompleted ||
        (!requestPending &&
         m_world.m_pPendingBackupPursuit == pursuit)) {
        ResetPendingBackupCountdown();
    } else if (
        requestPending &&
        mayDispatchFallback &&
        m_world.m_nBackupFallbackAttempts <
            kBackupFallbackMaximumAttempts &&
        static_cast<LONG>(
            now - m_world.m_dwBackupFallbackAttemptAt) >= 0 &&
        m_config.m_szBackupFallbackVehicle[0]) {
        void* target = nfs::AITargetView(IPursuitView(pursuit).GetTarget().GetNativeObject()).GetSimable();
        if (target &&
            target == m_pursuit.GetSession().activeTarget) {
            const int attempt =
                m_world.m_nBackupFallbackAttempts;
            bool dispatched =
                DispatchPoliceBackupAtSafeTransform(
                    target, attempt);
            if (!dispatched &&
                attempt == 0 &&
                m_hooks.m_pScriptSpawnCop) {
                m_hooks.m_pScriptSpawnCop(
                    target,
                    m_config.m_szBackupFallbackVehicle,
                    true,
                    false);
                dispatched = true;
            }
            ++m_world.m_nBackupFallbackAttempts;
            m_world.m_dwBackupFallbackAttemptAt =
                now + kBackupFallbackRetryMs;
            static constexpr std::size_t kLineCapacity = 288;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "backup arrival fallback: pursuit=%p target=%p vehicle=%s attempt=%ld/%ld serviceDispatched=%ld",
                pursuit, target,
                m_config.m_szBackupFallbackVehicle,
                attempt + 1,
                kBackupFallbackMaximumAttempts,
                dispatched ? 1L : 0L);
            DebugWrite(line);
        }
    }

    if (liveUnits > 1 || managedUnits > 0) {
        if (!m_world.m_bBackupSpawnObserved) {
            static constexpr std::size_t kLineCapacity = 176;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "native police backup observed: pursuit=%p live=%ld managed=%ld",
                pursuit, liveUnits, managedUnits);
            DebugWrite(line);
            m_world.m_bBackupSpawnObserved = true;
        }
    }
}

int PoliceRuntime::OnPursuitSupportRequest(void* pursuit) {
    const int nativeRequest =
        m_hooks.m_pPursuitSupportRequest
            ? m_hooks.m_pPursuitSupportRequest(pursuit)
            : 0;
    if (nativeRequest > 0) {
        if (pursuit == m_pursuit.NativePursuit() &&
            m_pursuit.GetSession().OwnsPursuit(pursuit)) {
            m_world.m_bInitialSupportGranted = true;
            BeginBackupCountdown(
                pursuit,
                IPursuitView(pursuit).GetNumCops(),
                GetTickCount());
        }
        return nativeRequest;
    }

    // AICopManager owns its +B8/+BC support queue. Returning the request
    // through the stock IPursuit contract lets the manager publish, retry
    // and clear it atomically. The former out-of-band field writes could
    // leave a destroyed AIPursuit pointer in +BC after a race transition.
    // One unit needs only one valid road spawn and cannot deadlock the
    // request behind the race route's four-candidate requirement. Once it
    // is attached, the stock support profile remains free to schedule the
    // normal larger waves.
    constexpr int kInitialNativeSupportRequest = 1;
    if (!PoliceRuntimeHooksActive() ||
        !IPursuitView(pursuit).IsValid() ||
        pursuit != m_pursuit.NativePursuit() ||
        !m_pursuit.GetSession().OwnsPursuit(pursuit) ||
        m_world.m_bInitialSupportGranted ||
        IPursuitView(pursuit).GetPursuitStatus() !=
            PursuitStatus::InitialChase ||
        IPursuitView(pursuit).GetNumCops() != 1) {
        return nativeRequest;
    }

    if (m_world.m_pBackupPursuit != pursuit) {
        m_world.m_pBackupPursuit = pursuit;
        m_world.m_bBackupSpawnObserved = false;
    }
    m_world.m_bInitialSupportGranted = true;
    BeginBackupCountdown(
        pursuit,
        IPursuitView(pursuit).GetNumCops(),
        GetTickCount());
    static constexpr std::size_t kLineCapacity = 208;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "native IPursuit initial support granted: "
        "pursuit=%p request=%ld mode=%s",
        pursuit, kInitialNativeSupportRequest,
        PoliceArrestRaceActive() ? "race" : "freeroam");
    DebugWrite(line);
    return kInitialNativeSupportRequest;
}

}  // namespace cpa::runtime
