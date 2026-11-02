#include "platform/sdk.hpp"
#include "pursuit/pursuit_system.hpp"
#include "platform/logger.hpp"
#include "game/game.hpp"

#include <limits>

namespace cpa::runtime
{
bool CPursuitSystem::SelectFocus(
    native::ISimable* target)
{
    const auto* candidate = m_targeting.FindMutableTarget(target);
    if (!candidate || !m_targeting.IsCurrentWorldTarget(*candidate))
        return false;
    m_targeting.m_targets.GetFocusTarget() = target;
    return true;
}

bool CPursuitSystem::RefreshJoinRetry(DWORD now)
{
    bool joinRetryBlocked = false;
    if (ReadStatus().HasJoinFailed())
    {
        joinRetryBlocked = static_cast<LONG>(m_pursuit.GetJoinFailureUntil() - now) > 0;
        if (!joinRetryBlocked)
        {
            ResetParticipation();
            m_pursuit.GetJoinFailureUntil() = 0;
        }
    }

    return joinRetryBlocked;
}

void CPursuitSystem::ReleaseResolvedRaceTarget()
{
    g_pGame->pSound->SynchronizePoliceRadioContext();
    g_pGame->pSound->StopPolicePursuitMusic();
    m_pursuit.m_continuation.Reset();
    m_pursuit.GetPendingVehicle().Exchange(nullptr);
    m_pursuit.RequestInFlightVehicle() = nullptr;
    DetachPlayerFromPursuit();
    ResetBustedAiStopState();
    m_targeting.m_targets.GetFocusTarget() = nullptr;
    m_targeting.m_targets.GetNextRetargetTime() = 0;
}

RacePursuitRequestResult CPursuitSystem::TryStartRacePursuit(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    bool keyPressed,
    bool automatic
)
{
    PursuitTargetContext* target = m_targeting.FindMutableTarget(m_targeting.m_targets.GetFocusTarget());
    const auto canRequestPursuit = [this, automatic](const PursuitTargetContext& candidate)
    {
        return m_targeting.IsSelectablePursuitTarget(candidate, true) && (
                   automatic || m_targeting.IsRacerVisibleToPlayer(candidate.vehicle.GetNativeVehicle()));
    };
    if (target && !canRequestPursuit(*target))
    {
        target = nullptr;
        m_targeting.m_targets.GetFocusTarget() = nullptr;
    }
    if (!target && m_targeting.m_targets.GetTargetCount() > 0)
    {
        float nearest = std::numeric_limits<float>::max();
        for (int index = 0; index < m_targeting.m_targets.GetTargetCount(); ++index)
        {
            if (!canRequestPursuit(m_targeting.m_targets.GetTargets()[index]))
            {
                continue;
            }
            if (m_targeting.m_targets.GetTargets()[index].distanceToPlayerSquared < nearest)
            {
                nearest = m_targeting.m_targets.GetTargets()[index].distanceToPlayerSquared;
                target = &m_targeting.m_targets.GetTargets()[index];
            }
        }
    }
    if (!target)
    {
        return RacePursuitRequestResult::NoRequest;
    }

    m_targeting.m_targets.GetFocusTarget() = target->vehicle.GetNativeSimable();
    if (!keyPressed && !automatic)
    {
        return RacePursuitRequestResult::NoRequest;
    }
    if (!RequestJoin(playerVehicle, playerSimable, *target))
    {
        return RacePursuitRequestResult::Deferred;
    }
    static constexpr std::size_t kLineCapacity = 192;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "police race pursuit dispatched: source=%s target=%p race=%ld unit=%p",
        automatic ? "warrant" : "pursuit key",
        target->vehicle.GetNativeSimable(),
        target->raceIndex + 1,
        playerVehicle
    );
    NFSLog(line);
    return RacePursuitRequestResult::Started;
}

void CPursuitSystem::CompleteRacePursuit(bool victory)
{
    if (victory)
    {
        m_pursuit.m_continuation.Reset();
    }
    else
    {
        m_targeting.SuspendPoliceRacePursuit(EPolicePursuitTransitionReason::RaceCompleted, GetTickCount());
    }
    g_pGame->pPlayer->GetLifecycle().SetRaceActive(false);
    g_pGame->pPlayer->GetLifecycle().Suspend();
    g_pGame->pSound->StopPolicePursuitMusic(true);
    if (ReadStatus().IsActive() || ReadStatus().IsJoining() || GetRegisteredPursuit().IsValid())
    {
        DetachPlayerFromPursuit();
    }
    if (!victory)
    {
        g_pGame->pSound->GetRadio().Clear();
    }
    g_pGame->pSound->GetBullhorn().Clear();
    g_pGame->pSound->UpdatePlayerPoliceLights(g_pGame->pPlayer->GetPolicePlayer().GetLights().m_pVehicle, false);
}
} // namespace cpa::runtime
