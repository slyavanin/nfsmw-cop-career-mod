#include "pursuit/pursuit_system.hpp"
#include "game/game.hpp"
#include "platform/mw05/types.hpp"

#include "audio/sound_system.hpp"
#include "audio/audio_constants.hpp"
#include "pursuit/backup/backup_component.hpp"
#include "career/career_system.hpp"
#include "career/frontend/police_garage.hpp"
#include "platform/platform_constants.hpp"
#include "game/game_hooks.hpp"
#include "game/police_hook_state.hpp"
#include "ui/hud/hud_system.hpp"
#include "platform/mw05/native.hpp"
#include "pursuit/perpetrator.hpp"
#include "pursuit/pursuit.hpp"
#include "race/race_status.hpp"
#include "race/racer_drive_task.hpp"
#include "race/racer_tire_damage.hpp"
#include "vehicle/vehicle.hpp"
#include "pursuit/racer_bust_state.hpp"
#include "pursuit/pursuit_constants.hpp"
#include "pursuit/targeting_component.hpp"
#include "pursuit/pursuit_target.hpp"
#include "race/race_system.hpp"
#include "game/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstddef>
#include <cstring>

namespace cpa::runtime
{
using PursuitTargetContext = PursuitTarget;
using nfs::GRaceStatusView;
using nfs::IPursuitView;
using nfs::ISimableView;
using nfs::IVehicleView;
using nfs::PursuitStatus;

using namespace cpa::hooks;

namespace
{
bool CommitRacerBust(const IVehicleView& vehicle)
{
    const auto state = nfs::IRacerBustStateView::Find(vehicle);
    if (!state.CanCommit())
    {
        return false;
    }
    // Police arrests must synchronize the racer controller after AIPursuit
    // confirms Busted. This policy is not an IVehicle native method.
    const float progress = state.GetProgress();
    if ((!std::isfinite(progress) || progress < 1.0f) && !state.SetProgress(1.0f))
    {
        return false;
    }
    return state.IsReady() && state.Commit();
}
}

void CPursuitSystem::OnVehicleForceStopOff(native::IVehicle* vehicle, std::uint32_t flags)
{
    g_pGame->RefreshWorld();
    if (g_pGame->pRace->IsStoppedFinishedVehicle(vehicle))
    {
        flags &= ~game::vehicle_stop::ForceStop;
    }
    for (int i = 0; i < m_targeting.m_targets.GetTargetCount(); ++i)
    {
        const auto& target = m_targeting.m_targets.GetTargets()[i];
        if (target.vehicle.GetNativeVehicle() == vehicle && target.arrestedInFreeRoam && m_targeting.IsCurrentWorldTarget(target, false))
        {
            // Native AI cleanup may release the stop on every update.
            // Preserve arrest bits, but allow other stop owners to release theirs.
            flags &= ~game::vehicle_stop::ArrestedFreeRoam;
            break;
        }
    }
    g_pGame->pPlatform->GetHooks().m_pVehicleForceStopOff(vehicle, flags);
}

void CPursuitSystem::OnRacerDriveTaskUpdate(void* task, float dt)
{
    g_pGame->RefreshWorld();
    const nfs::RacerDriveTaskView driveTask(task);
    if (driveTask.IsValid())
    {
        native::IVehicle* vehicle = driveTask.GetVehicle();
        if (g_pGame->pRace->IsStoppedFinishedVehicle(vehicle))
        {
            // The native racer driving task does not consume InstantStop.
            // Use the verified rigid-body stop and prevent fresh acceleration.
            driveTask.GetRigidBody().StopMotion();
            return;
        }
        for (int i = 0; i < m_targeting.m_targets.GetTargetCount(); ++i)
        {
            auto& target = m_targeting.m_targets.GetTargets()[i];
            if (target.vehicle.GetNativeVehicle() != vehicle || !target.arrestedInFreeRoam || !m_targeting.IsCurrentWorldTarget(
                    target,
                    false
                ))
            {
                continue;
            }

            // ForceStop's InstantStop consumer is InputPlayer, not this AI.
            // Apply the same native rigid-body operations explicitly and
            // omit the driving calculation that would accelerate the racer.
            const auto body = driveTask.GetRigidBody();
            if (body.StopMotion())
            {
                if (!target.arrestPhysicsApplied)
                {
                    static constexpr std::size_t kLineCapacity = 192;
                    char line[kLineCapacity]{};
                    wsprintfA(
                        line,
                        "FREE ROAM arrest physics applied: vehicle=%p task=%p body=%p; driving task suppressed",
                        vehicle,
                        task,
                        body.GetNativeObject()
                    );
                    g_pGame->pPlatform->LogMessage(line);
                    target.arrestPhysicsApplied = true;
                }
            }
            return;
        }
    }
    driveTask.Update(dt);
    // Transition after the native task has finished using its borrowed body.
    // Physics-mode changes can replace that body and its suspension interfaces.
    if (driveTask.IsValid())
    {
        nfs::RacerTireDamage::Update(nfs::IVehicleView(driveTask.GetVehicle()));
    }
}

void CPursuitSystem::ResetBustedAiStopState()
{
    m_pursuit.GetArrest().m_pTarget = nullptr;
    m_pursuit.GetArrest().m_nTargetWorldGeneration = 0;
    m_pursuit.GetArrest().m_dwNextStopGoal = 0;
    m_pursuit.GetArrest().m_bStopGoalAssigned = false;
}

void CPursuitSystem::FormatPoliceTargetLabel(const PursuitTargetContext& target, char* text, std::size_t size)
{
    const char* name = target.vehicle.GetDisplayName();
    if (!name || !*name)
    {
        name = "RACER";
    }
    if (!g_pGame->pCareer->HasActivePoliceCareer())
    {
        lstrcpynA(text, name, static_cast<int>(size));
        return;
    }
    const auto experience = g_pGame->pCareer->GetPoliceCareerProfile().GetState().nExperience;
    const auto reward = g_pGame->pCareer->pProgression->GetArrestExperience(GetArrestRewardHeat(target));
    const auto available = g_pGame->pCareer->pProgression->AddExperience(experience, reward) - experience;
    std::snprintf(text, size, "%s  +%lu XP", name, static_cast<unsigned long>(available));
}

void CPursuitSystem::EnforceFreeRoamArrests(DWORD now)
{
    for (int index = 0; index < m_targeting.m_targets.GetTargetCount(); ++index)
    {
        auto& target = m_targeting.m_targets.GetTargets()[index];
        if (!target.arrestedInFreeRoam || target.despawnRequested || !m_targeting.IsCurrentWorldTarget(target, false) ||
            static_cast<LONG>(target.nextArrestStopEnforcement - now) > 0)
        {
            continue;
        }

        target.nextArrestStopEnforcement = now + kBustedVehicleForceStopRefreshMs;
        if (now - target.arrestedAt >= kArrestedVehicleDespawnDelayMs && g_pGame->pRace->GetStatus().IsFreeroam())
        {
            target.despawnRequested = true;
            if (target.vehicle.RequestDespawn())
            {
                g_pGame->pPlatform->LogMessage("FREE ROAM arrested racer queued for native despawn after 60 seconds");
                continue;
            }
            target.despawnRequested = false;
        }
        if (!nfs::IVehicleView(target.vehicle.GetNativeVehicle()).ForceStopOn(game::vehicle_stop::ArrestedFreeRoam))
        {
            continue;
        }
        if (!target.arrestStopApplied)
        {
            static constexpr std::size_t kLineCapacity = 192;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "native IVehicle::ForceStopOn(ForceStop|InstantStop) " "latched for "
                "FREE ROAM arrest: target=%p vehicle=%p " "world=%lu",
                target.vehicle.GetNativeSimable(),
                target.vehicle.GetNativeVehicle(),
                static_cast<unsigned long>(target.worldGeneration)
            );
            g_pGame->pPlatform->LogMessage(line);
        }
        target.arrestStopApplied = true;
    }
}

float CPursuitSystem::GetArrestRewardHeat(const PursuitTargetContext& target)
{
    const auto pursuitView = GetPursuit(target.pursuit);
    const float heat = target.vehicle.GetPerpetrator().GetHeat();
    if (cpa::nfs::IsCompletedPursuit(pursuitView.GetPursuitStatus(), pursuitView.IsPerpBusted())
        && target.lastPursuitHeat >= 1.0f)
    {
        return target.lastPursuitHeat;
    }
    return std::isfinite(heat) && heat >= 1.0f ? heat : target.lastPursuitHeat >= 1.0f ? target.lastPursuitHeat : 1.0f;
}

void CPursuitSystem::RecordPlayerArrest(const PursuitTargetContext& target, float heat)
{
    PoliceArrestEvent event{};
    event.target = target.worldVehicle;
    event.heat = heat;
    const char* displayName = target.vehicle.GetDisplayName();
    lstrcpynA(event.displayName, displayName && *displayName ? displayName : "RACER", sizeof(event.displayName));
    event.awardedExperience = g_pGame->pCareer->pGarage->RecordCurrentVehicleArrest(heat);
    const auto race = g_pGame->pRace->GetStatus();
    if (g_pGame->pCareer->HasActivePoliceCareer() && g_pGame->pCareer->GetPoliceCareerProfile().HasActivePoliceProfile()
        && (!race.IsRacing() || race.GetContext() == nfs::RaceContext::Career))
    {
        auto& profile = g_pGame->pCareer->GetPoliceCareerProfile();
        const auto before = profile.GetState();
        const auto completed = profile.RecordMilestoneArrest(
            target.milestoneProfile,
            target.milestoneBin,
            target.milestoneArrest
        );
        event.completedMilestones = completed;
        const auto after = profile.GetState();
        const auto index = PoliceCampaignDirector::GetCaseIndexForBin(target.milestoneBin);
        char diagnostic[320]{};
        std::snprintf(
            diagnostic,
            sizeof(diagnostic),
            "Milestone arrest: assignment=%u bin=%u currentBin=%u identityMatch=%u seconds=%.3f "
            "quick=%u->%u completedMask=%u",
            static_cast<unsigned>(target.milestoneArrest.assignment),
            static_cast<unsigned>(target.milestoneBin),
            static_cast<unsigned>(after.nCurrentBin),
            target.milestoneProfile == profile.GetActiveIdentity() ? 1u : 0u,
            static_cast<double>(target.milestoneArrest.seconds),
            index < PoliceCampaignCaseCount ? static_cast<unsigned>(before.nQuickMilestoneArrests[index]) : 0u,
            index < PoliceCampaignCaseCount ? static_cast<unsigned>(after.nQuickMilestoneArrests[index]) : 0u,
            static_cast<unsigned>(completed)
        );
        g_pGame->pPlatform->LogMessage(diagnostic);
    }
    m_arrestListeners.NotifyListeners(
        [&event](IPoliceArrestListener& listener)
        {
            listener.OnPoliceArrestRecorded(event);
        }
    );
}

void CPursuitSystem::UpdateBustedAiRacerControl(DWORD now, bool debugArrest)
{
    // Retain physical arrests independently of the active pursuit. Native
    // GRacerInfo may already be busted when target selection detaches it.
    const auto race = g_pGame->pRace->GetStatus();
    for (int index = 0; index < m_targeting.m_targets.GetTargetCount(); ++index)
    {
        auto& target = m_targeting.m_targets.GetTargets()[index];
        if (target.source == EPursuitTargetSource::Race && !target.arrestedInFreeRoam && m_targeting.
            IsCurrentWorldTarget(target, false) && (
                race.FindRacer(target.vehicle.GetNativeSimable()).IsBusted() || g_pGame->pRace->GetRace().IsArrestedOpponent(
                    race.GetParameters(),
                    target.vehicle.GetNativeSimable()
                )))
        {
            target.arrestedInFreeRoam = true;
            target.arrestedAt = now;
            target.nextArrestStopEnforcement = 0;
            target.actionableViolation = false;
        }
    }
    EnforceFreeRoamArrests(now);
    native::IPursuit* pursuit = ReadStatus().activePursuit;
    const auto pursuitView = GetPursuit(pursuit);
    const bool busted = ReadStatus().IsActive() && pursuitView.IsValid()
        && (debugArrest || pursuitView.IsPerpBusted() || pursuitView.GetPursuitStatus() == PursuitStatus::Busted);
    if (!busted)
    {
        ResetBustedAiStopState();
        EnforceFreeRoamArrests(now);
        return;
    }

    g_pGame->pSound->SuppressLostVisualUntil(now + kLostVisualHandoffSuppressionMs);

    auto* target = m_targeting.FindMutableTarget(ReadStatus().activeTarget);
    if (!target || target->worldGeneration != ReadStatus().activeWorldGeneration
        || !m_targeting.IsCurrentWorldTarget(*target))
    {
        g_pGame->pPlatform->LogMessage("busted target ignored: no longer belongs to current world");
        ResetBustedAiStopState();
        EnforceFreeRoamArrests(now);
        return;
    }
    if (m_pursuit.GetArrest().m_pTarget != target->vehicle.GetNativeSimable() || m_pursuit.GetArrest().m_nTargetWorldGeneration != target->
        worldGeneration)
    {
        ResetBustedAiStopState();
        m_pursuit.GetArrest().m_pTarget = target->vehicle.GetNativeSimable();
        m_pursuit.GetArrest().m_nTargetWorldGeneration = target->worldGeneration;
    }
    if (debugArrest)
    {
        if (target->arrestedInFreeRoam || g_pGame->pRace->IsResolvedRaceOpponent(target->vehicle.GetNativeSimable()))
        {
            return;
        }
        g_pGame->pPlatform->LogMessage("debug Y: arresting current active pursuit target");
        // Bypass only the wait for native arrest progress; ownership checks,
        // reward accounting, stop enforcement and race resolution stay shared.
        m_pursuit.GetArrest().m_dwNextStopGoal = 0;
    }
    const float arrestHeat = GetArrestRewardHeat(*target);
    // Refresh the terminal facts before CommitRacerBust/DetachPlayerFromPursuit
    // can release the task. Periodic targeting snapshots may be one tick old.
    float duration = -1.0f;
    int losses = -1;
    if (target->milestonePursuit == pursuit && target->milestoneJoinedAt >= 0.0f
        && pursuitView.ReadOutcomeStatistics(duration, losses))
    {
        if (std::isfinite(duration) && duration >= target->milestoneJoinedAt)
        {
            target->milestoneArrest.seconds = std::max(
                target->milestoneArrest.seconds,
                duration - target->milestoneJoinedAt
            );
        }
        // This path has already confirmed Busted. A terminal timer reset
        // must not erase the last valid participating-time snapshot.
        if (losses >= 0)
        {
            target->milestoneArrest.copsDestroyed = std::max(target->milestoneArrest.copsDestroyed, losses);
        }
        target->milestoneArrest.heat = arrestHeat;
    }
    const bool raceArrest = target->source == EPursuitTargetSource::Race && g_pGame->pRace->IsPoliceArrestRaceActive() &&
                            g_pGame->pRace->GetRaceParameters() != nullptr;
    if (!raceArrest)
    {
        if (target->source != EPursuitTargetSource::FreeRoam)
        {
            nfs::IVehicleView(target->vehicle.GetNativeVehicle()).ForceStopOn();
            return;
        }
        const bool firstLatch = !target->arrestedInFreeRoam;
        target->arrestedInFreeRoam = true;
        target->actionableViolation = false;
        if (firstLatch)
        {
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
        g_pGame->pSound->SynchronizePoliceRadioContext();
        DetachPlayerFromPursuit();
        m_pursuit.GetPendingVehicle().Exchange(nullptr);
        m_targeting.m_targets.GetFocusTarget() = nullptr;
        m_targeting.m_targets.GetDetection().Reset();
        ClearStartPursuitRequest();
        m_pursuit.m_continuation.Reset();
        m_backup.ResetPoliceBackupObservation();
        ResetBustedAiStopState();
        g_pGame->pPlayer->GetPolicePlayer().GetPursuitAI().StartPatrol();
        g_pGame->pPlatform->LogMessage("FREE ROAM arrest completed; player returned to patrol");
        return;
    }

    if (static_cast<LONG>(m_pursuit.GetArrest().m_dwNextStopGoal - now) > 0)
    {
        EnforceFreeRoamArrests(now);
        return;
    }
    if (m_pursuit.GetArrest().m_bStopGoalAssigned)
    {
        return;
    }
    m_pursuit.GetArrest().m_dwNextStopGoal = now + kBustedVehicleForceStopRefreshMs;

    if (!target->arrestedInFreeRoam)
    {
        target->arrestedInFreeRoam = true;
        target->arrestedAt = now;
        target->nextArrestStopEnforcement = 0;
        target->actionableViolation = false;
    }
    EnforceFreeRoamArrests(now);
    const nfs::IVehicleView racerVehicle(target->vehicle.GetNativeVehicle());
    // CommitRacerBust can detach the native offender synchronously. Retain
    // the terminal radio state before that transition, as in free roam.
    g_pGame->pSound->SynchronizePoliceRadioContext();
    if (CommitRacerBust(racerVehicle))
    {
        const bool recorded = g_pGame->pRace->RecordArrestedOpponent(g_pGame->pRace->GetRaceParameters(), target->vehicle.GetNativeSimable());
        if (recorded)
        {
            RecordPlayerArrest(*target, arrestHeat);
        }
        static constexpr std::size_t kLineCapacity = 256;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native racer arrest committed through " "IRacerBustState: target=%p vehicle=%p "
            "raceRecorded=%ld arrested=%ld",
            target->vehicle.GetNativeSimable(),
            target->vehicle.GetNativeVehicle(),
            recorded ? 1L : 0L,
            g_pGame->pRace->GetRace().GetArrestedOpponentCount()
        );
        g_pGame->pPlatform->LogMessage(line);
        m_pursuit.GetArrest().m_bStopGoalAssigned = true;
        return;
    }

    // Compatibility fallback for race vehicles without IRacerBustState.
    // This is the same IVehicle call used by the native busted-racer path;
    // AIGoalStopShort belongs to the police cleanup branch instead.
    if (!racerVehicle.ForceStopOn())
    {
        return;
    }
    if (!m_pursuit.GetArrest().m_bStopGoalAssigned)
    {
        const bool recorded = g_pGame->pRace->RecordArrestedOpponent(g_pGame->pRace->GetRaceParameters(), target->vehicle.GetNativeSimable());
        if (recorded)
        {
            RecordPlayerArrest(*target, arrestHeat);
        }
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native IVehicle::ForceStopOn used for race arrest " "fallback: target=%p vehicle=%p raceRecorded=%ld",
            target->vehicle.GetNativeSimable(),
            target->vehicle.GetNativeVehicle(),
            recorded ? 1L : 0L
        );
        g_pGame->pPlatform->LogMessage(line);
        m_pursuit.GetArrest().m_bStopGoalAssigned = true;
    }
}
} // namespace cpa::runtime
