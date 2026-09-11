#include "runtime/police_runtime.hpp"
#include "core/platform_constants.hpp"

#include <cstddef>
#include "nfs/perpetrator.hpp"
#include "career/police_garage.hpp"
#include "runtime/runtime_constants.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace cpa::runtime {

using namespace cpa::hooks;

void PoliceRuntime::ResetBustedAiStopState() {
    m_pursuit.GetArrest().m_pTarget = nullptr;
    m_pursuit.GetArrest().m_nTargetWorldGeneration = 0;
    m_pursuit.GetArrest().m_dwNextStopGoal = 0;
    m_pursuit.GetArrest().m_bStopGoalAssigned = false;
}

void PoliceRuntime::EnforceFreeRoamArrests(DWORD now) {
    for (int index = 0;
         index < m_pursuit.TargetCount();
         ++index) {
        auto& target =
            m_pursuit.GetTargets()[index];
        if (!target.arrestedInFreeRoam ||
            target.despawnRequested ||
            !IsCurrentWorldTarget(target, false) ||
            static_cast<LONG>(
                target.nextArrestStopEnforcement - now) > 0) {
            continue;
        }

        target.nextArrestStopEnforcement =
            now + kBustedVehicleForceStopRefreshMs;
        if (static_cast<DWORD>(now - target.arrestedAt) >= kArrestedVehicleDespawnDelayMs &&
            GRaceStatusView::Get().IsFreeroam()) {
            target.despawnRequested = true;
            if (ISimableView(target.simable).RequestDespawn()) {
                DebugWrite("FREE ROAM arrested racer queued for native despawn after 60 seconds");
                continue;
            }
            target.despawnRequested = false;
        }
        if (!IVehicleView(target.vehicle).ForceStopOn(
                game::vehicle_stop::ArrestedFreeRoam)) {
            continue;
        }
        if (!target.arrestStopApplied) {
            static constexpr std::size_t kLineCapacity = 192;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "native IVehicle::ForceStopOn(ForceStop|InstantStop) "
                "latched for "
                "FREE ROAM arrest: target=%p vehicle=%p "
                "world=%lu",
                target.simable,
                target.vehicle,
                static_cast<unsigned long>(
                    target.worldGeneration));
            DebugWrite(line);
        }
        target.arrestStopApplied = true;
    }
}

float PoliceRuntime::ArrestRewardHeat(const PursuitTargetContext& target) {
    const float heat = cpa::nfs::IPerpetratorView::Find(IVehicleView(target.vehicle)).GetHeat();
    if (cpa::nfs::IsCompletedPursuit(IPursuitView(target.pursuit).GetPursuitStatus(),
            IPursuitView(target.pursuit).IsPerpBusted()) && target.lastPursuitHeat >= 1.0f)
        return target.lastPursuitHeat;
    return std::isfinite(heat) && heat >= 1.0f ? heat :
        target.lastPursuitHeat >= 1.0f ? target.lastPursuitHeat : 1.0f;
}

void PoliceRuntime::RecordPlayerArrest(const PursuitTargetContext& target, float heat) {
    static constexpr std::size_t kNameCapacity = 192;
    char name[kNameCapacity]{};
    const char* displayName = IVehicleView(target.vehicle).GetDisplayName();
    lstrcpynA(name, displayName && *displayName ? displayName : "RACER", sizeof(name));
    const auto awarded = cpa::career::CPoliceGarage::RecordCurrentVehicleArrest(heat);
    m_hud.QueueArrestExperience(name, awarded);
}

void PoliceRuntime::FormatPoliceTargetLabel(const PursuitTargetContext& target, char* text, std::size_t size) {
    const char* name = IVehicleView(target.vehicle).GetDisplayName();
    if (!name || !*name) name = "RACER";
    if (!m_policeCareerMenu.HasActivePoliceCareer()) {
        lstrcpynA(text, name, static_cast<int>(size));
        return;
    }
    const auto experience = m_policeCareerProfile.State().nExperience;
    const auto reward = cpa::PoliceCareerProgression::ArrestExperience(ArrestRewardHeat(target));
    const auto available = cpa::PoliceCareerProgression::AddExperience(experience, reward) - experience;
    std::snprintf(text, size, "%s  +%lu XP", name, static_cast<unsigned long>(available));
}

void PoliceRuntime::UpdateBustedAiRacerControl(DWORD now, bool debugArrest) {
    // Retain physical arrests independently of the active pursuit. Native
    // GRacerInfo may already be busted when target selection detaches it.
    const auto race = GRaceStatusView::Get();
    for (int index = 0; index < m_pursuit.TargetCount(); ++index) {
        auto& target = m_pursuit.GetTargets()[index];
        if (target.source == EPursuitTargetSource::Race &&
            !target.arrestedInFreeRoam && IsCurrentWorldTarget(target, false) &&
            (race.FindRacer(target.simable).IsBusted() ||
             m_race.IsArrestedOpponent(race.GetParameters(), target.simable))) {
            target.arrestedInFreeRoam = true;
            target.arrestedAt = now;
            target.nextArrestStopEnforcement = 0;
            target.actionableViolation = false;
        }
    }
    EnforceFreeRoamArrests(now);
    void* pursuit =
        m_pursuit.GetSession().activePursuit;
    const bool busted =
        m_pursuit.GetSession().IsActive() &&
        IPursuitView(pursuit).IsValid() &&
        (debugArrest || IPursuitView(pursuit).IsPerpBusted() ||
         IPursuitView(pursuit).GetPursuitStatus() ==
             PursuitStatus::Busted);
    if (!busted) {
        ResetBustedAiStopState();
        EnforceFreeRoamArrests(now);
        return;
    }

    m_world.m_dwSuppressLostVisualUntil =
        now + kLostVisualHandoffSuppressionMs;

    auto* target = FindPursuitTarget(
        m_pursuit.GetSession().activeTarget);
    if (!target ||
        target->worldGeneration !=
            m_pursuit.GetSession().activeWorldGeneration ||
        !IsCurrentWorldTarget(*target)) {
        DebugWrite(
            "busted target ignored: no longer belongs to current world");
        ResetBustedAiStopState();
        EnforceFreeRoamArrests(now);
        return;
    }
    if (m_pursuit.GetArrest().m_pTarget != target->simable ||
        m_pursuit.GetArrest().m_nTargetWorldGeneration !=
            target->worldGeneration) {
        ResetBustedAiStopState();
        m_pursuit.GetArrest().m_pTarget = target->simable;
        m_pursuit.GetArrest().m_nTargetWorldGeneration =
            target->worldGeneration;
    }
    if (debugArrest) {
        if (target->arrestedInFreeRoam ||
            IsResolvedRaceOpponent(target->simable)) return;
        DebugWrite("debug Y: arresting current active pursuit target");
        // Bypass only the wait for native arrest progress; ownership checks,
        // reward accounting, stop enforcement and race resolution stay shared.
        m_pursuit.GetArrest().m_dwNextStopGoal = 0;
    }
    const float arrestHeat = ArrestRewardHeat(*target);
    const bool raceArrest =
        target->source == EPursuitTargetSource::Race &&
        PoliceArrestRaceActive() &&
        RaceParameters() != nullptr;
    if (!raceArrest) {
        if (target->source !=
            EPursuitTargetSource::FreeRoam) {
            IVehicleView(target->vehicle).ForceStopOn();
            return;
        }
        const bool firstLatch =
            !target->arrestedInFreeRoam;
        target->arrestedInFreeRoam = true;
        target->actionableViolation = false;
        if (firstLatch) {
            RecordPlayerArrest(*target, arrestHeat);
            target->arrestedAt = now;
            target->despawnRequested = false;
            target->arrestStopApplied = false;
            target->arrestPhysicsApplied = false;
            target->nextArrestStopEnforcement = 0;
        }
        EnforceFreeRoamArrests(now);
        // The stopped offender can outlive its native pursuit task. Release
        // PlayerCar only after latching the arrest; waiting for EndPursuit
        // leaves detection blocked by an otherwise valid terminal task.
        SynchronizePoliceRadioContext();
        DetachPlayerFromPursuit();
        InterlockedExchangePointer(&m_pursuit.PendingVehicle(), nullptr);
        m_pursuit.FocusTarget() = nullptr;
        m_pursuit.GetDetection() = {};
        m_pursuit.GetDetection().m_bPursuitKeyWasDown =
            (GetAsyncKeyState(m_config.m_nPursuitKey) & cpa::platform::KeyDownMask) != 0;
        m_pursuitContinuation.Reset();
        ResetPoliceBackupObservation();
        ResetBustedAiStopState();
        m_player.GetPursuitAI().StartPatrol();
        DebugWrite("FREE ROAM arrest completed; player returned to patrol");
        return;
    }

    if (static_cast<LONG>(
            m_pursuit.GetArrest().m_dwNextStopGoal - now) > 0) {
        EnforceFreeRoamArrests(now);
        return;
    }
    if (m_pursuit.GetArrest().m_bStopGoalAssigned) return;
    m_pursuit.GetArrest().m_dwNextStopGoal =
        now + kBustedVehicleForceStopRefreshMs;

    if (!target->arrestedInFreeRoam) {
        target->arrestedInFreeRoam = true;
        target->arrestedAt = now;
        target->nextArrestStopEnforcement = 0;
        target->actionableViolation = false;
    }
    EnforceFreeRoamArrests(now);
    const IVehicleView racerVehicle(
        target->vehicle);
    if (racerVehicle.CommitRacerBust()) {
        const bool recorded =
            m_race.AddArrestedOpponent(
                RaceParameters(),
                target->simable);
        if (recorded) RecordPlayerArrest(*target, arrestHeat);
        static constexpr std::size_t kLineCapacity = 256;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native racer arrest committed through "
            "IRacerBustState: target=%p vehicle=%p "
            "raceRecorded=%ld arrested=%ld",
            target->simable, target->vehicle,
            recorded ? 1L : 0L,
            m_race.GetArrestedOpponentCount());
        DebugWrite(line);
        m_pursuit.GetArrest().m_bStopGoalAssigned = true;
        return;
    }

    // Compatibility fallback for race vehicles without IRacerBustState.
    // This is the same IVehicle call used by the native busted-racer path;
    // AIGoalStopShort belongs to the police cleanup branch instead.
    if (!racerVehicle.ForceStopOn()) {
        return;
    }
    if (!m_pursuit.GetArrest().m_bStopGoalAssigned) {
        const bool recorded =
            m_race.AddArrestedOpponent(
                RaceParameters(), target->simable);
        if (recorded) RecordPlayerArrest(*target, arrestHeat);
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native IVehicle::ForceStopOn used for race arrest "
            "fallback: target=%p vehicle=%p raceRecorded=%ld",
            target->simable, target->vehicle,
            recorded ? 1L : 0L);
        DebugWrite(line);
        m_pursuit.GetArrest().m_bStopGoalAssigned = true;
    }
}

}  // namespace cpa::runtime
