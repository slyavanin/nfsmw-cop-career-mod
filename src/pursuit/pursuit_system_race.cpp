#include "pursuit/pursuit_system.hpp"
#include "game/game.hpp"

#include <limits>

namespace cpa::runtime
{
bool CPursuitSystem::ObservePursuitKey(bool down)
{
    auto& detection = m_pursuit.GetDetection();
    const bool pressed = down && !detection.m_bPursuitKeyWasDown;
    detection.m_bPursuitKeyWasDown = down;
    return pressed;
}

bool CPursuitSystem::RefreshJoinRetry(DWORD now)
{
    bool joinRetryBlocked = false;
    if (g_pGame->pPlayer->Session().HasJoinFailed())
    {
        joinRetryBlocked = static_cast<LONG>(m_pursuit.JoinFailureUntil() - now) > 0;
        if (!joinRetryBlocked)
        {
            g_pGame->pPlayer->Session().Reset();
            m_pursuit.JoinFailureUntil() = 0;
        }
    }

    return joinRetryBlocked;
}

void CPursuitSystem::ReleaseResolvedRaceTarget()
{
    g_pGame->pSound->SynchronizePoliceRadioContext();
    g_pGame->pSound->StopPolicePursuitMusic();
    m_pursuitContinuation.Reset();
    m_pursuit.PendingVehicle().Exchange(nullptr);
    m_pursuit.RequestInFlightVehicle() = nullptr;
    DetachPlayerFromPursuit();
    ResetBustedAiStopState();
    m_pursuit.FocusTarget() = nullptr;
    m_pursuit.NextRetargetTime() = 0;
}

RacePursuitRequestResult CPursuitSystem::TryStartRacePursuit(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    bool keyPressed,
    bool automatic
)
{
    PursuitTargetContext* target = m_targeting.FindPursuitTarget(m_pursuit.FocusTarget());
    const auto canRequestPursuit = [this, automatic](const PursuitTargetContext& candidate)
    {
        return m_targeting.IsSelectablePursuitTarget(candidate, true) && (
                   automatic || m_targeting.IsRacerVisibleToPlayer(candidate.vehicle));
    };
    if (target && !canRequestPursuit(*target))
    {
        target = nullptr;
        m_pursuit.FocusTarget() = nullptr;
    }
    if (!target && m_pursuit.TargetCount() > 0)
    {
        float nearest = std::numeric_limits<float>::max();
        for (int index = 0; index < m_pursuit.TargetCount(); ++index)
        {
            if (!canRequestPursuit(m_pursuit.GetTargets()[index]))
            {
                continue;
            }
            if (m_pursuit.GetTargets()[index].distanceToPlayerSquared < nearest)
            {
                nearest = m_pursuit.GetTargets()[index].distanceToPlayerSquared;
                target = &m_pursuit.GetTargets()[index];
            }
        }
    }
    if (!target)
    {
        return RacePursuitRequestResult::NoRequest;
    }

    m_pursuit.FocusTarget() = target->simable;
    if (!keyPressed && !automatic)
    {
        return RacePursuitRequestResult::NoRequest;
    }
    if (!m_targeting.DispatchNativeCopToSpeedingRacer(playerVehicle, playerSimable, *target))
    {
        return RacePursuitRequestResult::Deferred;
    }
    static constexpr std::size_t kLineCapacity = 192;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "police race pursuit dispatched: source=%s target=%p race=%ld unit=%p",
        automatic ? "warrant" : "pursuit key",
        target->simable,
        target->raceIndex + 1,
        playerVehicle
    );
    g_pGame->pPlatform->LogMessage(line);
    return RacePursuitRequestResult::Started;
}

void CPursuitSystem::CompleteRacePursuit(bool victory)
{
    if (victory)
    {
        m_pursuitContinuation.Reset();
    }
    else
    {
        m_targeting.SuspendPoliceRacePursuit(EPolicePursuitTransitionReason::RaceCompleted, GetTickCount());
    }
    g_pGame->pPlayer->Lifecycle().SetRaceActive(false);
    g_pGame->pPlayer->Lifecycle().Suspend();
    g_pGame->pSound->StopPolicePursuitMusic(true);
    if (g_pGame->pPlayer->Session().IsActive() || g_pGame->pPlayer->Session().IsJoining() || g_pGame->pAI->GetPursuit(
            m_pursuit.NativePursuit()
        ).IsValid())
    {
        DetachPlayerFromPursuit();
    }
    if (!victory)
    {
        g_pGame->pSound->Radio().Clear();
    }
    g_pGame->pSound->Bullhorn().Clear();
    g_pGame->pSound->UpdatePlayerPoliceLights(g_pGame->pPlayer->PolicePlayer().GetLights().m_pVehicle, false);
}
} // namespace cpa::runtime
