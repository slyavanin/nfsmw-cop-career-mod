#include "pursuit/pursuit_component.hpp"
#include "nfs/game.hpp"
#include "nfs/mw05/types.hpp"

#include "audio/audio_component.hpp"
#include "audio/constants/audio_constants.hpp"
#include "backup/backup_component.hpp"
#include "career/career_component.hpp"
#include "career/police_garage.hpp"
#include "core/constants/platform_constants.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/hud_component.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/perpetrator.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/race_status.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/constants/pursuit_constants.hpp"
#include "pursuit/targeting_component.hpp"
#include "pursuit/types/pursuit_target.hpp"
#include "race/race_component.hpp"
#include "runtime/types/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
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

void PursuitComponent::ResetBustedAiStopState()
{
    m_pursuit.GetArrest().m_pTarget = nullptr;
    m_pursuit.GetArrest().m_nTargetWorldGeneration = 0;
    m_pursuit.GetArrest().m_dwNextStopGoal = 0;
    m_pursuit.GetArrest().m_bStopGoalAssigned = false;
}

void PursuitComponent::FormatPoliceTargetLabel(const PursuitTargetContext& target, char* text, std::size_t size)
{
    const char* name = IVehicleView(target.vehicle).GetDisplayName();
    if (!name || !*name)
    {
        name = "RACER";
    }
    if (!m_careerComponent.PoliceCareerMenu().HasActivePoliceCareer())
    {
        lstrcpynA(text, name, static_cast<int>(size));
        return;
    }
    const auto experience = m_careerComponent.PoliceCareerProfile().State().nExperience;
    const auto reward = PoliceCareerProgression::ArrestExperience(ArrestRewardHeat(target));
    const auto available = PoliceCareerProgression::AddExperience(experience, reward) - experience;
    std::snprintf(text, size, "%s  +%lu XP", name, static_cast<unsigned long>(available));
}

void PursuitComponent::EnforceFreeRoamArrests(DWORD now)
{
    for (int index = 0; index < m_pursuit.TargetCount(); ++index)
    {
        auto& target = m_pursuit.GetTargets()[index];
        if (!target.arrestedInFreeRoam || target.despawnRequested || !m_targetingComponent.IsCurrentWorldTarget(
                target,
                false
            ) || static_cast<LONG>(target.nextArrestStopEnforcement - now) > 0)
        {
            continue;
        }

        target.nextArrestStopEnforcement = now + kBustedVehicleForceStopRefreshMs;
        if (now - target.arrestedAt >= kArrestedVehicleDespawnDelayMs && g_pGame->GetRaceStatus().IsFreeroam())
        {
            target.despawnRequested = true;
            if (ISimableView(target.simable).RequestDespawn())
            {
                m_log("FREE ROAM arrested racer queued for native despawn after 60 seconds");
                continue;
            }
            target.despawnRequested = false;
        }
        if (!IVehicleView(target.vehicle).ForceStopOn(game::vehicle_stop::ArrestedFreeRoam))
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
                target.simable,
                target.vehicle,
                static_cast<unsigned long>(target.worldGeneration)
            );
            m_log(line);
        }
        target.arrestStopApplied = true;
    }
}

float PursuitComponent::ArrestRewardHeat(const PursuitTargetContext& target)
{
    const float heat = nfs::IPerpetratorView::Find(IVehicleView(target.vehicle)).GetHeat();
    if (cpa::nfs::IsCompletedPursuit(
            IPursuitView(target.pursuit).GetPursuitStatus(),
            IPursuitView(target.pursuit).IsPerpBusted()
        ) && target.lastPursuitHeat >= 1.0f)
    {
        return target.lastPursuitHeat;
    }
    return std::isfinite(heat) && heat >= 1.0f ? heat : target.lastPursuitHeat >= 1.0f ? target.lastPursuitHeat : 1.0f;
}

void PursuitComponent::RecordPlayerArrest(const PursuitTargetContext& target, float heat)
{
    static constexpr std::size_t kNameCapacity = 192;
    char name[kNameCapacity]{};
    const char* displayName = IVehicleView(target.vehicle).GetDisplayName();
    lstrcpynA(name, displayName && *displayName ? displayName : "RACER", sizeof(name));
    const auto awarded = career::CPoliceGarage::RecordCurrentVehicleArrest(heat);
    m_hudComponent.Hud().QueueArrestExperience(name, awarded);
}

void PursuitComponent::UpdateBustedAiRacerControl(DWORD now, bool debugArrest)
{
    // Retain physical arrests independently of the active pursuit. Native
    // GRacerInfo may already be busted when target selection detaches it.
    const auto race = g_pGame->GetRaceStatus();
    for (int index = 0; index < m_pursuit.TargetCount(); ++index)
    {
        auto& target = m_pursuit.GetTargets()[index];
        if (target.source == EPursuitTargetSource::Race && !target.arrestedInFreeRoam && m_targetingComponent.
            IsCurrentWorldTarget(target, false) && (
                race.FindRacer(target.simable).IsBusted() || m_raceComponent.Race().IsArrestedOpponent(
                    race.GetParameters(),
                    target.simable
                )))
        {
            target.arrestedInFreeRoam = true;
            target.arrestedAt = now;
            target.nextArrestStopEnforcement = 0;
            target.actionableViolation = false;
        }
    }
    EnforceFreeRoamArrests(now);
    native::IPursuit* pursuit = m_pursuit.GetSession().activePursuit;
    const bool busted = m_pursuit.GetSession().IsActive() && IPursuitView(pursuit).IsValid() && (
                            debugArrest || IPursuitView(pursuit).IsPerpBusted() || IPursuitView(pursuit).
                            GetPursuitStatus() == PursuitStatus::Busted);
    if (!busted)
    {
        ResetBustedAiStopState();
        EnforceFreeRoamArrests(now);
        return;
    }

    m_audioComponent.State().m_dwSuppressLostVisualUntil = now + kLostVisualHandoffSuppressionMs;

    auto* target = m_targetingComponent.FindPursuitTarget(m_pursuit.GetSession().activeTarget);
    if (!target || target->worldGeneration != m_pursuit.GetSession().activeWorldGeneration || !m_targetingComponent.
        IsCurrentWorldTarget(*target))
    {
        m_log("busted target ignored: no longer belongs to current world");
        ResetBustedAiStopState();
        EnforceFreeRoamArrests(now);
        return;
    }
    if (m_pursuit.GetArrest().m_pTarget != target->simable || m_pursuit.GetArrest().m_nTargetWorldGeneration != target->
        worldGeneration)
    {
        ResetBustedAiStopState();
        m_pursuit.GetArrest().m_pTarget = target->simable;
        m_pursuit.GetArrest().m_nTargetWorldGeneration = target->worldGeneration;
    }
    if (debugArrest)
    {
        if (target->arrestedInFreeRoam || m_raceComponent.IsResolvedRaceOpponent(target->simable))
        {
            return;
        }
        m_log("debug Y: arresting current active pursuit target");
        // Bypass only the wait for native arrest progress; ownership checks,
        // reward accounting, stop enforcement and race resolution stay shared.
        m_pursuit.GetArrest().m_dwNextStopGoal = 0;
    }
    const float arrestHeat = ArrestRewardHeat(*target);
    const bool raceArrest = target->source == EPursuitTargetSource::Race && m_raceComponent.PoliceArrestRaceActive() &&
                            m_raceComponent.RaceParameters() != nullptr;
    if (!raceArrest)
    {
        if (target->source != EPursuitTargetSource::FreeRoam)
        {
            IVehicleView(target->vehicle).ForceStopOn();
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
        m_audioComponent.SynchronizePoliceRadioContext();
        DetachPlayerFromPursuit();
        m_pursuit.PendingVehicle().Exchange(nullptr);
        m_pursuit.FocusTarget() = nullptr;
        m_pursuit.GetDetection() = {};
        m_pursuit.GetDetection().m_bPursuitKeyWasDown =
        (GetAsyncKeyState(m_config.m_nPursuitKey) & platform::KeyDownMask) != 0;
        m_pursuitContinuation.Reset();
        m_backupComponent.ResetPoliceBackupObservation();
        ResetBustedAiStopState();
        m_player.GetPursuitAI().StartPatrol();
        m_log("FREE ROAM arrest completed; player returned to patrol");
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
    const IVehicleView racerVehicle(target->vehicle);
    // CommitRacerBust can detach the native offender synchronously. Retain
    // the terminal radio state before that transition, as in free roam.
    m_audioComponent.SynchronizePoliceRadioContext();
    if (racerVehicle.CommitRacerBust())
    {
        const bool recorded = m_raceComponent.Race().AddArrestedOpponent(
            m_raceComponent.RaceParameters(),
            target->simable
        );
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
            target->simable,
            target->vehicle,
            recorded ? 1L : 0L,
            m_raceComponent.Race().GetArrestedOpponentCount()
        );
        m_log(line);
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
        const bool recorded = m_raceComponent.Race().AddArrestedOpponent(
            m_raceComponent.RaceParameters(),
            target->simable
        );
        if (recorded)
        {
            RecordPlayerArrest(*target, arrestHeat);
        }
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native IVehicle::ForceStopOn used for race arrest " "fallback: target=%p vehicle=%p raceRecorded=%ld",
            target->simable,
            target->vehicle,
            recorded ? 1L : 0L
        );
        m_log(line);
        m_pursuit.GetArrest().m_bStopGoalAssigned = true;
    }
}
} // namespace cpa::runtime
