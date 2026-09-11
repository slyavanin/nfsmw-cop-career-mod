#include "runtime/police_runtime.hpp"
#include "runtime/runtime_constants.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace cpa::runtime {

using namespace cpa::hooks;

void PoliceRuntime::FinalizePoliceRace(
        void* playerSimable, bool victory) {
    if (!IsReadable(playerSimable) ||
        !GRaceStatusView::Get().FindRacer(playerSimable).IsValid() ||
        m_race.GetRuntime().m_bResolutionInProgress ||
        !m_race.GetRules().IsRunning()) {
        return;
    }

    if (victory) {
        m_pursuitContinuation.Reset();
    } else {
        SuspendPoliceRacePursuit(
            EPolicePursuitTransitionReason::
                RaceCompleted,
            GetTickCount());
    }
    m_lifecycle.SetRaceActive(false);
    m_lifecycle.Suspend();
    StopPolicePursuitMusic(true);
    if (m_pursuit.GetSession().IsActive() ||
        m_pursuit.GetSession().IsJoining() ||
        IPursuitView(m_pursuit.NativePursuit()).IsValid()) {
        DetachPlayerFromPursuit();
    }
    m_pursuit.GetRadio().Clear();
    m_pursuit.GetBullhorn().Clear();
    UpdatePlayerPoliceLights(
        m_player.GetLights().m_pVehicle, false);

    m_race.GetRuntime().m_bResolutionInProgress = true;

    // Publish arrested opponents into GRaceStatus without re-entering the
    // finish-line function with a Simable already transitioned by
    // CommitRacerBust. The latter queues an invalid asynchronous frontend
    // operation and crashes after this function returns.
    int publishedArrests = 0;
    int publishedFinishers = 0;
    const GRaceStatusView raceStatus =
        GRaceStatusView::Get();
    for (int index = 0;
         index < m_race.GetArrestedOpponentCount();
         ++index) {
        void* arrested =
            m_race.GetArrestedOpponent(index);
        const auto racer =
            raceStatus.FindRacer(arrested);
        if (racer.PublishBustedDidNotFinish()) {
            ++publishedArrests;
        }
    }
    for (int index = 0;
         index < m_race.GetFinishedOpponentCount();
         ++index) {
        void* finisher =
            m_race.GetFinishedOpponent(index);
        const auto racer =
            raceStatus.FindRacer(finisher);
        if (racer.PublishFinished()) {
            ++publishedFinishers;
        }
    }
    // The finish-line notifier recalculates placement from track progress
    // and emits the ordinary race script event. Police results are owned
    // by arrests, so publish the result before emitting any frontend event.
    const bool playerPublished =
        raceStatus.PublishPoliceResult(playerSimable, victory);
    const bool raceClosed =
        playerPublished && raceStatus.SetActivelyRacing(false);
    if (!raceClosed) {
        m_race.GetRuntime().m_bResolutionInProgress = false;
        DebugWrite("police result publication failed; completion deferred");
        return;
    }
    // The native finish script first publishes the transient placement
    // message. Its HUD action later constructs EShowResults, but a police
    // objective has no player finish-line action to perform that second
    // step. Queue it for the end of this HUD tick, after the final access
    // to the outgoing HUD object.
    const bool raceOverMessageQueued =
        victory && raceStatus.ShowRaceOverMessage();

    PoliceCampaignResult campaignResult{};
    if (m_policeCareerMenu.HasActivePoliceCareer()) {
        const int arrestedCount =
            m_race.GetRules().ArrestedCount();
        const int escapedCount =
            m_race.GetFinishedOpponentCount();
        campaignResult =
            m_policeCareerProfile.RecordRaceResult(
                victory,
                static_cast<std::uint8_t>(std::min(
                    std::max(arrestedCount, 0), 255)),
                static_cast<std::uint8_t>(std::min(
                    std::max(escapedCount, 0), 255)),
                victory ? raceStatus.GetCareerCashReward() : 0u);
        if (campaignResult.bChanged) {
            char campaignLine[320]{};
            wsprintfA(
                campaignLine,
                "Police Career result committed: victory=%ld "
                "case=%u operation=%u regular=%ld warrant=%ld "
                "caseClosed=%ld campaignComplete=%ld "
                "experienceAwarded=%lu nextCaseBin=%u",
                victory ? 1L : 0L,
                static_cast<unsigned>(campaignResult.nCaseIndex),
                static_cast<unsigned>(campaignResult.nOperationIndex),
                campaignResult.bRegularOperationCompleted ? 1L : 0L,
                campaignResult.bWarrantCompleted ? 1L : 0L,
                campaignResult.bCaseClosed ? 1L : 0L,
                campaignResult.bCampaignCompleted ? 1L : 0L,
                static_cast<unsigned long>(
                    campaignResult.nAwardedExperience),
                static_cast<unsigned>(
                    campaignResult.nNewCurrentBin));
            DebugWrite(campaignLine);
        }
    }
    m_world.m_bRaceDefeatMessagePending = !victory;
    m_world.m_bRaceDefeatMessageShown = false;
    m_world.m_dwRaceDefeatMessageAt = 0;
    m_world.m_bPostRaceResultsPending = true;
    m_race.GetRuntime().m_bResolutionInProgress = false;
    m_race.GetRules().MarkFinalized();

    // The frontend consumes the summary asynchronously. Preserve the
    // event-scoped finish roster until GRaceStatus leaves this world;
    // otherwise the finished racers become valid pursuit targets again
    // during the transition.
    char line[352]{};
    wsprintfA(
        line,
        "police %s objective handed to native race finish: "
        "player=%p raceOverMessage=%ld "
        "playerPublished=%ld raceClosed=%ld "
        "publishedArrests=%ld publishedFinishers=%ld "
        "arrested=%ld/%ld",
        victory ? "victory" : "failure",
        playerSimable,
        raceOverMessageQueued ? 1L : 0L,
        playerPublished ? 1L : 0L,
        raceClosed ? 1L : 0L,
        publishedArrests,
        publishedFinishers,
        m_race.GetRules().ArrestedCount(),
        m_race.GetRules().OpponentCount());
    DebugWrite(line);
}

void PoliceRuntime::ShowPendingPostRaceResults(CHudWidgetArray& hud) {
    if (!m_world.m_bPostRaceResultsPending) {
        return;
    }

    if (m_world.m_bRaceDefeatMessagePending) {
        m_world.m_bRaceDefeatMessagePending = false;
        m_world.m_bRaceDefeatMessageShown =
            hud.GetGenericMessage().RequestPoliceRaceDefeat();
        m_world.m_dwRaceDefeatMessageAt = GetTickCount();
        if (!m_world.m_bRaceDefeatMessageShown) {
            DebugWrite("police defeat HUD message unavailable; opening results");
        }
    }
    if (m_world.m_bRaceDefeatMessageShown &&
        static_cast<DWORD>(GetTickCount() - m_world.m_dwRaceDefeatMessageAt) < 3000u) {
        return;
    }
    m_world.m_bRaceDefeatMessageShown = false;

    // Clear first: EShowResults changes the frontend package immediately
    // and may prevent this HUD widget from receiving another tick.
    m_world.m_bPostRaceResultsPending = false;
    const bool shown =
        GRaceStatusView::Get().ShowPostRaceResults();
    DebugWrite(
        shown
            ? "native PostRace_Results frontend opened"
            : "failed to construct native EShowResults event");
}

void PoliceRuntime::ResolveLastKnockoutRacer(void* playerSimable) {
    const auto race = GRaceStatusView::Get();
    if (!race.IsRaceTimerRunning() ||
        !race.FindRacer(playerSimable).IsValid()) return;

    void* survivor = nullptr;
    bool hasKnockedOutOpponent = false;
    for (int index = 0; index < race.GetRacerCount(); ++index) {
        const auto racer = race.GetRacer(index);
        if (!racer.IsValid()) return;
        void* simable = racer.GetSimable();
        if (simable == playerSimable) continue;
        // Use actual knockout flags, not a guessed/custom race-type enum.
        // A race with only one opponent must not finish at its start.
        hasKnockedOutOpponent |= racer.IsKnockedOut();
        if (racer.IsEliminated() ||
            IsResolvedRaceOpponent(simable)) continue;
        if (!simable || survivor) return;
        survivor = simable;
    }
    if (!hasKnockedOutOpponent || !survivor) return;

    // PlayerCar remains immune to knockout, but is not a racing opponent.
    // Publish through the police finish adapter: the original script
    // would still count PlayerCar and wait for another elimination.
    OnNotifyRaceFinished(survivor);
}

bool PoliceRuntime::UpdatePoliceRaceObjective(
        void* playerVehicle,
        void* playerSimable,
        DWORD now) {
    // Observe the edge even while joining/active or paused: holding H
    // must not start another pursuit when the current target disappears.
    const bool keyDown =
        (GetAsyncKeyState(m_config.m_nPursuitKey) & 0x8000) != 0;
    const bool keyPressed = keyDown &&
        !m_pursuit.GetDetection().m_bPursuitKeyWasDown;
    m_pursuit.GetDetection().m_bPursuitKeyWasDown = keyDown;
    const bool raceActive =
        PoliceArrestRaceActive();
    const int nativeRaceMode =
        raceActive ? CurrentRaceType() : -1;
    const int raceMode =
        raceActive
            ? (nativeRaceMode >= 0
                   ? nativeRaceMode
                   : static_cast<int>(
                         PoliceRaceMode::NativeOther))
            : -1;
    if (raceActive) {
        ResolveLastKnockoutRacer(playerSimable);
    }
    const PoliceRaceRoster roster =
        ReadPoliceRaceRoster(playerSimable);

    // Clear a failed join after its feedback interval; retrying still
    // requires a fresh key press, just like the initial pursuit.
    bool joinRetryBlocked = false;
    if (m_pursuit.GetSession().HasJoinFailed()) {
        joinRetryBlocked = static_cast<LONG>(
                m_pursuit.JoinFailureUntil() - now) > 0;
        if (!joinRetryBlocked) {
            m_pursuit.GetSession().Reset();
            m_pursuit.JoinFailureUntil() = 0;
        }
    }

    void* pursuitTarget =
        m_pursuit.GetSession().activeTarget;
    if (IsResolvedRaceOpponent(
            pursuitTarget)) {
        // A finish notification is authoritative even when
        // GRacerInfo::mFinishedRacing is published later in the frame.
        // End only this unit's pursuit; the police race remains active
        // and will select another unresolved opponent.
        InterlockedExchangePointer(
            &m_pursuit.PendingVehicle(), nullptr);
        m_pursuit.RequestInFlightVehicle() =
            nullptr;
        DetachPlayerFromPursuit();
        ResetBustedAiStopState();
        m_pursuit.FocusTarget() = nullptr;
        m_pursuit.NextRetargetTime() = 0;
        m_race.GetRuntime().m_dwNextPursuit =
            now + m_config.m_dwPursuitRequestCooldown;
        DebugWrite(
            "finished racer detached from police pursuit; "
            "race objective continues");
    }

    void* pursuit =
        m_pursuit.GetSession().activePursuit;
    PoliceRacePursuitState pursuitState =
        PoliceRacePursuitState::None;
    if (m_pursuit.GetSession().IsActive() &&
        IPursuitView(pursuit).IsValid()) {
        pursuitState =
            m_race.ClassifyPursuit(pursuit);
    }

    const auto update = m_race.GetRules().Synchronize(
        RaceParameters(), raceMode, raceActive,
        roster, pursuitState, now);
    if (update.started) {
        m_race.GetRuntime().m_bFinishSuppressionLogged = false;
        m_race.GetRuntime().m_dwNextPursuit = now;
        char line[160]{};
        wsprintfA(
            line,
            "police race objective active: mode=%ld arrest all %ld racers",
            raceMode, roster.opponents);
        DebugWrite(line);
    }
    if (update.objectiveChanged) {
        char line[192]{};
        wsprintfA(
            line,
            "police race objective: arrested=%ld/%ld "
            "escaped=%ld disabled=%ld",
            roster.arrested, roster.opponents,
            roster.escaped,
            roster.disabledWithoutArrest);
        DebugWrite(line);
    }
    if (update.finalizeVictory ||
        update.finalizeFailure) {
        FinalizePoliceRace(
            playerSimable,
            update.finalizeVictory);
        return true;
    }
    if (IsGameAudioPaused() || joinRetryBlocked ||
        !m_race.GetRules().IsRunning() ||
        m_pursuit.GetSession().IsJoining() ||
        m_pursuit.GetSession().IsActive() ||
        IPursuitView(m_pursuit.NativePursuit()).IsValid() ||
        static_cast<LONG>(
            m_race.GetRuntime().m_dwNextPursuit - now) > 0) {
        return false;
    }

    PursuitTargetContext* target =
        FindPursuitTarget(m_pursuit.FocusTarget());
    if (target &&
        !IsSelectablePursuitTarget(
            *target, true)) {
        target = nullptr;
        m_pursuit.FocusTarget() = nullptr;
    }
    if (!target && m_pursuit.TargetCount() > 0) {
        float nearest =
            3.402823466e+38F;
        for (int index = 0;
             index < m_pursuit.TargetCount();
             ++index) {
            if (!IsSelectablePursuitTarget(
                    m_pursuit.GetTargets()[index],
                    true)) {
                continue;
            }
            if (m_pursuit.GetTargets()[index].
                    distanceToPlayerSquared <
                nearest) {
                nearest = m_pursuit.GetTargets()[index].
                    distanceToPlayerSquared;
                target = &m_pursuit.GetTargets()[index];
            }
        }
    }
    if (!target) return false;

    m_pursuit.FocusTarget() = target->simable;
    if (!keyPressed) return false;
    if (!DispatchNativeCopToSpeedingRacer(
            playerVehicle, playerSimable,
            *target)) {
        m_race.GetRuntime().m_dwNextPursuit = now + 250u;
        return false;
    }
    m_race.GetRuntime().m_dwNextPursuit =
        now + m_config.m_dwPursuitRequestCooldown;
    char line[192]{};
    wsprintfA(
        line,
        "police race pursuit dispatched by pursuit key: "
        "target=%p race=%ld unit=%p",
        target->simable, target->raceIndex + 1,
        playerVehicle);
    DebugWrite(line);
    return false;
}

void PoliceRuntime::OnKnockoutRacer(void* racerSimable) {
    void* player = nullptr;
    if (!m_race.GetRuntime().m_bResolutionInProgress &&
        PoliceArrestRaceActive() && PolicePlayerMode(nullptr, &player) &&
        (!racerSimable || racerSimable == player)) {
        // This script function also stops the vehicle and sends event 3.
        // Clearing GRacerInfo::mKnockedOut afterwards is too late.
        return;
    }
    m_hooks.m_pKnockoutRacer(racerSimable);
}

int PoliceRuntime::OnNotifyRaceFinished(void* racerSimable) {
    if (!m_hooks.m_pNotifyRaceFinished) return 0;
    void* playerSimable = nullptr;
    if (m_race.GetRuntime().m_bResolutionInProgress ||
        !PoliceArrestRaceActive() ||
        !PolicePlayerMode(nullptr, &playerSimable)) {
        return m_hooks.m_pNotifyRaceFinished(racerSimable);
    }
    // Native null means PlayerCar, not an unrelated participant.
    if (!racerSimable || racerSimable == playerSimable) {
        if (!m_race.GetRuntime().m_bFinishSuppressionLogged) {
            DebugWrite("ignored PlayerCar finish in police race; arrest objective remains active");
            m_race.GetRuntime().m_bFinishSuppressionLogged = true;
        }
        return 0;
    }
    const auto race = GRaceStatusView::Get();
    const auto racer = race.FindRacer(racerSimable);
    if (!racer.IsValid()) {
        return m_hooks.m_pNotifyRaceFinished(racerSimable);
    }
    if (racer.IsBusted() ||
        m_race.IsArrestedOpponent(race.GetParameters(), racerSimable)) {
        return 0;
    }
    if (m_race.AddFinishedOpponent(race.GetParameters(), racerSimable)) {
        racer.PublishFinished();
        DebugWrite("racer finished; removed from police targets; objective continues");
    }
    // The original sends event 4 to the racing script, which can eliminate
    // the last PlayerCar or end the event before the arrest controller runs.
    return 0;
}

}  // namespace cpa::runtime
