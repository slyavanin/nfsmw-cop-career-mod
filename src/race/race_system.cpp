#include "race/race_system.hpp"
#include "game/game.hpp"
#include "platform/platform_constants.hpp"
#include "pursuit/pursuit_constants.hpp"

#include <cstddef>

namespace cpa::runtime
{
using nfs::GRaceStatusView;

void CRaceSystem::OnRacerBustedUpdateRanks(native::GRaceStatus* nativeStatus)
{
    // Race -> freeroam can leave racers in GRaceStatus after its parameters
    // are cleared. Native 0x005FDEB5 dereferences those parameters unchecked.
    // This tail-jump hook runs AFTER native bust flags and timer updates;
    // returning still lets AIPursuit execute its native ForceStop call.
    if (!GetStatus(nativeStatus).UpdateRanks())
    {
        g_pGame->pPlatform->LogMessage("racer busted: skipped race rank update without race parameters");
    }
}

GRaceStatusView CRaceSystem::GetStatus() const
{
    return g_pGame->pPlatform->pMemory->ImageBase() ? GRaceStatusView::Get() : GRaceStatusView{};
}

bool CRaceSystem::RaceIsActive()
{
    return GetStatus().IsRacing();
}

native::GRaceParameters* CRaceSystem::RaceParameters()
{
    return GetStatus().GetParameters();
}

bool CRaceSystem::PoliceArrestRaceActive()
{
    // Callers establish police-player mode separately. Its race outcome
    // must not depend on Rework's pursuit-race switch: otherwise the
    // installed knockout/finish guards pass PlayerCar to the stock script
    // and the arrest objective never runs (pursuitRaces=0, require=1).
    // Keep protection and objective completion behind the same boundary.
    return RaceIsActive() && !UsesStandardRacerRules();
}

bool CRaceSystem::PoliceRaceFeaturesEnabled()
{
    return PoliceArrestRaceActive() && g_pGame->pPlatform->Configuration().m_bReworkPursuitRacesEnabled;
}

bool CRaceSystem::IsResolvedRaceOpponent(native::ISimable* racerSimable)
{
    if (!racerSimable)
    {
        return false;
    }
    native::GRaceParameters* const event = RaceParameters();
    return m_race.IsArrestedOpponent(event, racerSimable) || m_race.IsFinishedOpponent(event, racerSimable) ||
           GetStatus().FindRacer(racerSimable).IsBusted();
}

bool CRaceSystem::RacerInfoAllowsTarget(native::ISimable* simable)
{
    const GRaceStatusView race = GetStatus();
    if (m_race.IsArrestedOpponent(race.GetParameters(), simable) || m_race.IsFinishedOpponent(
            race.GetParameters(),
            simable
        ))
    {
        return false;
    }
    const auto racer = race.FindRacer(simable);
    return racer.IsAvailablePursuitTarget();
}

void CRaceSystem::OnKnockoutRacer(native::ISimable* racerSimable)
{
    native::ISimable* player = nullptr;
    if (!m_race.GetRuntime().m_bResolutionInProgress && PoliceArrestRaceActive() && g_pGame->pPursuit->PolicePlayerMode(
            nullptr,
            &player
        ) && (!racerSimable || racerSimable == player))
    {
        // This script function also stops the vehicle and sends event 3.
        // Clearing GRacerInfo::mKnockedOut afterwards is too late.
        return;
    }
    g_pGame->pPlatform->Hooks().m_pKnockoutRacer(racerSimable);
}

int CRaceSystem::OnNotifyRaceFinished(native::ISimable* racerSimable)
{
    if (!g_pGame->pPlatform->Hooks().m_pNotifyRaceFinished)
    {
        return 0;
    }
    if (UsesStandardRacerRules())
    {
        return g_pGame->pPlatform->Hooks().m_pNotifyRaceFinished(racerSimable);
    }
    // SetActivelyRacing(false) disables PoliceArrestRaceActive before the
    // car necessarily leaves the finish trigger. Keep the published result
    // authoritative even after the objective/controller has been reset.
    // Approved victory uses the original trampoline directly at HUD handoff.
    if (m_results.IsCompletedEvent(RaceParameters()))
    {
        g_pGame->pPlatform->LogMessage("ignored late finish notification for completed police race");
        return 0;
    }
    native::ISimable* playerSimable = nullptr;
    if (m_race.GetRuntime().m_bResolutionInProgress || !PoliceArrestRaceActive() || !g_pGame->pPursuit->
        PolicePlayerMode(nullptr, &playerSimable))
    {
        return g_pGame->pPlatform->Hooks().m_pNotifyRaceFinished(racerSimable);
    }
    // Native null means PlayerCar, not an unrelated participant.
    if (!racerSimable || racerSimable == playerSimable)
    {
        if (!m_race.GetRuntime().m_bFinishSuppressionLogged)
        {
            g_pGame->pPlatform->LogMessage("ignored PlayerCar finish in police race; arrest objective remains active");
            m_race.GetRuntime().m_bFinishSuppressionLogged = true;
        }
        return 0;
    }
    const auto race = GetStatus();
    const auto racer = race.FindRacer(racerSimable);
    if (!racer.IsValid())
    {
        return g_pGame->pPlatform->Hooks().m_pNotifyRaceFinished(racerSimable);
    }
    if (racer.IsBusted() || m_race.IsArrestedOpponent(race.GetParameters(), racerSimable))
    {
        return 0;
    }
    if (m_race.AddFinishedOpponent(race.GetParameters(), racerSimable))
    {
        racer.PublishFinished();
        StopFinishedVehicle(racerSimable);
        g_pGame->pPlatform->LogMessage("racer finished; removed from police targets; objective continues");
    }
    // The original sends event 4 to the racing script, which can eliminate
    // the last PlayerCar or end the event before the arrest controller runs.
    return 0;
}

void CRaceSystem::ClearFinishedVehicles()
{
    m_finishedVehicles.Reset();
}

void CRaceSystem::OnWorldUnloading()
{
    ClearFinishedVehicles();
    m_race.Reset();
    m_start = {};
    m_boss = {};
    m_results.Reset();
    m_observedRaceEvent = nullptr;
    m_observedRacing = false;
}

void CRaceSystem::SynchronizeGameplayReadiness()
{
    const auto raceStatus = GetStatus();
    if (raceStatus.IsRacing())
    {
        native::GRaceParameters* const event = raceStatus.GetParameters();
        if (m_start.event != event)
        {
            m_start.event = event;
            m_start.gameplayReady = false;
            m_start.deferredLogged = false;
        }
        if (!m_start.gameplayReady && raceStatus.IsRaceTimerRunning())
        {
            m_start.gameplayReady = true;
            static constexpr std::size_t kLineCapacity = 224;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "native race timer started; police runtime enabled after pre-race NIS: mode=%ld pursuitRaces=%ld",
                raceStatus.GetRaceType(),
                g_pGame->pPlatform->Configuration().m_bReworkPursuitRacesEnabled ? 1L : 0L
            );
            g_pGame->pPlatform->LogMessage(line);
        }
        if (!m_start.gameplayReady && !m_start.deferredLogged)
        {
            g_pGame->pPlatform->LogMessage("police runtime deferred until pre-race NIS and countdown complete");
            m_start.deferredLogged = true;
        }
    }
    else
    {
        m_start.event = nullptr;
        m_start.gameplayReady = false;
        m_start.deferredLogged = false;
    }
}

bool CRaceSystem::IsGameplayReady() const
{
    return !GetStatus().IsRacing() || m_start.gameplayReady;
}

void CRaceSystem::SynchronizeRaceLifecycle()
{
    const auto race = GetStatus();
    if (!race.IsValid() || race.IsLoading())
    {
        OnWorldUnloading();
        return;
    }
    const bool racing = race.IsRacing();
    const bool starting = racing && (!m_observedRacing || m_observedRaceEvent != race.GetParameters());
    m_observedRacing = racing;
    m_observedRaceEvent = race.GetParameters();
    if (!starting)
    {
        return;
    }

    // Restart can reuse both GRaceParameters and world vehicles. A new racing
    // interval, not pointer identity alone, owns the resolved-opponent records.
    // Release only our retained stops on vehicles in the new native roster.
    m_finishedVehicles.ReleaseForRace(race, *g_pGame->pWorld, g_pGame->pPlatform->Hooks().m_pVehicleForceStopOff);
    g_pGame->pPursuit->ReleaseRaceArrests(race);
    m_race.Reset();
    m_start = {};
    m_boss = {};
    m_results.Reset();
    g_pGame->pPlatform->LogMessage("new race interval: cleared previous police results and retained racer stops");
    m_listeners.NotifyListeners(
        [](IRaceListener& listener)
        {
            listener.OnRaceIntervalStarted();
        }
    );
}

void CRaceSystem::UpdateFinishedVehicles(DWORD now)
{
    m_finishedVehicles.Update(*g_pGame->pWorld, now, &CPlatformSystem::LogMessage);
}

bool CRaceSystem::IsStoppedFinishedVehicle(native::IVehicle* vehicle) const
{
    return m_finishedVehicles.Contains(vehicle, *g_pGame->pWorld);
}

bool CRaceSystem::UpdateRaceArrestObjective(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    DWORD now,
    int raceMode
)
{
    // Observe the edge even while joining/active or paused: holding H
    // must not start another pursuit when the current target disappears.
    const bool keyDown = (GetAsyncKeyState(g_pGame->pPlatform->Configuration().m_nPursuitKey) & platform::KeyDownMask)
                         != 0;
    const bool keyPressed = g_pGame->pPursuit->ObservePursuitKey(keyDown);
    const bool raceActive = PoliceArrestRaceActive();
    const PoliceRaceRoster roster = ReadPoliceRaceRoster(playerSimable);

    // Clear a failed join after its feedback interval; retrying still
    // requires a fresh key press, just like the initial pursuit.
    const bool joinRetryBlocked = g_pGame->pPursuit->RefreshJoinRetry(now);

    // Native EndPursuit may finish the session before this HUD tick. Finish()
    // retains candidateTarget, so the recorded arrest must still be consumed.
    native::ISimable* pursuitTarget = g_pGame->pPlayer->Session().activeTarget
                                          ? g_pGame->pPlayer->Session().activeTarget
                                          : g_pGame->pPlayer->Session().candidateTarget;
    if (IsResolvedRaceOpponent(pursuitTarget))
    {
        // A finish notification is authoritative even when
        // GRacerInfo::mFinishedRacing is published later in the frame.
        // End only this unit's pursuit; the police race remains active
        // and will select another unresolved opponent.
        g_pGame->pPursuit->ReleaseResolvedRaceTarget();
        m_race.GetRuntime().m_dwNextPursuit = now + g_pGame->pPlatform->Configuration().m_dwPursuitRequestCooldown;
        g_pGame->pPlayer->PolicePlayer().GetPursuitAI().StartPatrol();
        g_pGame->pPlatform->LogMessage("resolved racer detached; music stopped; selecting next race pursuit candidate");
    }

    native::IPursuit* pursuit = g_pGame->pPlayer->Session().activePursuit;
    PoliceRacePursuitState pursuitState = PoliceRacePursuitState::None;
    if (g_pGame->pPlayer->Session().IsActive() && g_pGame->pAI->GetPursuit(pursuit).IsValid())
    {
        pursuitState = m_race.ClassifyPursuit(pursuit);
    }

    const auto update = m_race.GetRules().Synchronize(
        RaceParameters(),
        raceMode,
        raceActive,
        roster,
        pursuitState,
        now
    );
    if (update.started)
    {
        m_results.BeginObjective();
        m_boss.opponentBin = GetStatus().GetBlacklistOpponentBin();
        m_boss.result = BossOperationResult::None;
        m_boss.exitFailureLogged = false;
        m_boss.briefingPending = m_boss.opponentBin != 0;
        m_race.GetRuntime().m_bFinishSuppressionLogged = false;
        m_race.GetRuntime().m_dwNextPursuit = now;
        static constexpr std::size_t kLineCapacity = 160;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "police race objective active: mode=%ld required=%ld opponents=%ld",
            raceMode,
            m_race.GetRules().RequiredArrestCount(),
            roster.opponents
        );
        g_pGame->pPlatform->LogMessage(line);
    }
    if (update.objectiveChanged)
    {
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "police race objective: arrested=%ld/%ld " "escaped=%ld disabled=%ld",
            roster.arrested,
            roster.opponents,
            roster.escaped,
            roster.disabledWithoutArrest
        );
        g_pGame->pPlatform->LogMessage(line);
    }
    if (m_boss.opponentBin && (m_boss.result != BossOperationResult::None || GetStatus().FindRacer(playerSimable).
                               IsDisabled()))
    {
        if (m_boss.result == BossOperationResult::None)
        {
            m_boss.result = BossOperationResult::UnitDisabled;
        }
        FinalizePoliceRace(playerSimable, false);
        return true;
    }
    if (update.finalizeVictory || update.finalizeFailure)
    {
        FinalizePoliceRace(playerSimable, update.finalizeVictory);
        return true;
    }
    if (g_pGame->pSound->IsGameAudioPaused() || joinRetryBlocked || !m_race.GetRules().IsRunning() || g_pGame->pPlayer->
        Session().IsJoining() || g_pGame->pPlayer->Session().IsActive() || g_pGame->pAI->GetPursuit(
            g_pGame->pPursuit->Pursuit().NativePursuit()
        ).IsValid() || static_cast<LONG>(m_race.GetRuntime().m_dwNextPursuit - now) > 0)
    {
        return false;
    }

    const auto request = g_pGame->pPursuit->TryStartRacePursuit(
        playerVehicle,
        playerSimable,
        keyPressed,
        m_boss.opponentBin != 0
    );
    if (request == RacePursuitRequestResult::Deferred)
    {
        m_race.GetRuntime().m_dwNextPursuit = now + kRacePursuitRetryMs;
    }
    else if (request == RacePursuitRequestResult::Started)
    {
        m_race.GetRuntime().m_dwNextPursuit = now + g_pGame->pPlatform->Configuration().m_dwPursuitRequestCooldown;
    }
    return false;
}

int CRaceSystem::CurrentRaceType()
{
    return GetStatus().GetRaceType();
}

bool CRaceSystem::IsRaceOpponent(native::ISimable* racerSimable, native::ISimable* playerSimable)
{
    if (!racerSimable || racerSimable == playerSimable)
    {
        return false;
    }
    return GetStatus().ContainsRacer(racerSimable);
}

PoliceRaceRoster CRaceSystem::ReadPoliceRaceRoster(native::ISimable* playerSimable)
{
    PoliceRaceRoster roster{};
    const GRaceStatusView race = GetStatus();
    roster.requiredArrests = CurrentObjective().requiredArrests;
    for (int index = 0; index < race.GetRacerCount(); ++index)
    {
        const auto info = race.GetRacer(index);
        native::ISimable* simable = info.GetSimable();
        if (!simable || simable == playerSimable)
        {
            continue;
        }
        ++roster.opponents;
        if (m_race.IsFinishedOpponent(race.GetParameters(), simable))
        {
            ++roster.escaped;
            continue;
        }
        if (info.IsBusted() || m_race.IsArrestedOpponent(race.GetParameters(), simable))
        {
            ++roster.arrested;
            continue;
        }
        if (info.IsFinished())
        {
            ++roster.escaped;
        }
        else if (info.IsDisabled() || info.DidNotFinish())
        {
            ++roster.disabledWithoutArrest;
        }
    }
    // Native teardown may remove the Simable from the live game-element
    // table before the final HUD tick. Event records remain authoritative.
    for (int i = 0; i < m_race.GetArrestedOpponentCount(); ++i)
    {
        native::ISimable* racer = m_race.GetArrestedOpponent(i);
        if (m_race.IsArrestedOpponent(race.GetParameters(), racer) && !race.ContainsRacer(racer))
        {
            ++roster.opponents;
            ++roster.arrested;
        }
    }
    for (int i = 0; i < m_race.GetFinishedOpponentCount(); ++i)
    {
        native::ISimable* racer = m_race.GetFinishedOpponent(i);
        if (m_race.IsFinishedOpponent(race.GetParameters(), racer) && !race.ContainsRacer(racer))
        {
            ++roster.opponents;
            ++roster.escaped;
        }
    }
    return roster;
}

void CRaceSystem::StopFinishedVehicle(native::ISimable* simable)
{
    m_finishedVehicles.Stop(g_pGame->pVehicles->GetSimable(simable), *g_pGame->pWorld, GetTickCount());
}
} // namespace cpa::runtime
