#include "runtime/police_runtime.hpp"
#include <limits>

#include <cstddef>
#include "core/platform_constants.hpp"
#include "runtime/runtime_constants.hpp"
#include "nfs/feng_package.hpp"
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
        !m_race.GetRules().IsRunning() ||
        (victory && !m_hooks.m_pNotifyRaceFinished)) {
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
    // Native bust flags can arrive before our active-pursuit callback.
    // Publish the same roster that the objective used to decide victory.
    for (int index = 0; index < raceStatus.GetRacerCount(); ++index) {
        const auto racer = raceStatus.GetRacer(index);
        void* simable = racer.GetSimable();
        if (!simable || simable == playerSimable) continue;
        if (racer.IsBusted() || m_race.IsArrestedOpponent(
                raceStatus.GetParameters(), simable)) {
            m_race.AddArrestedOpponent(raceStatus.GetParameters(), simable);
            if (racer.PublishBustedDidNotFinish()) ++publishedArrests;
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
    // Victory must pass through the player finish notifier to credit the
    // native career. The winning post-race flow is a separate script action,
    // dispatched afterwards at HUD handoff. Busted opponents must never enter
    // the finish notifier.
    const bool playerPublished = !victory &&
        raceStatus.PublishPoliceResult(playerSimable, false);
    const bool raceClosed = !victory && playerPublished &&
        raceStatus.SetActivelyRacing(false);
    if (!victory && !raceClosed) {
        m_race.GetRuntime().m_bResolutionInProgress = false;
        DebugWrite("police result publication failed; completion deferred");
        return;
    }
    m_world.m_pCompletedPoliceRaceEvent = raceStatus.GetParameters();
    m_world.m_pPendingVictoryPlayer = victory ? playerSimable : nullptr;
    m_world.m_pPendingVictoryEvent = victory ? raceStatus.GetParameters() : nullptr;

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
                    std::max(arrestedCount, 0), kMaximumCampaignResultCount)),
                static_cast<std::uint8_t>(std::min(
                    std::max(escapedCount, 0), kMaximumCampaignResultCount)),
                victory ? raceStatus.GetCareerCashReward() : 0u);
        if (campaignResult.bChanged) {
            static constexpr std::size_t kCampaignLineCapacity = 320;
            char campaignLine[kCampaignLineCapacity]{};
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
    static constexpr std::size_t kLineCapacity = 352;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "police %s objective handed to native race finish: "
        "player=%p nativeVictoryPending=%ld "
        "playerPublished=%ld raceClosed=%ld "
        "publishedArrests=%ld publishedFinishers=%ld "
        "arrested=%ld/%ld",
        victory ? "victory" : "failure",
        playerSimable,
        victory ? 1L : 0L,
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

    if (m_world.m_pPendingVictoryPlayer) {
        void* player = m_world.m_pPendingVictoryPlayer;
        void* event = m_world.m_pPendingVictoryEvent;
        m_world.m_pPendingVictoryPlayer = nullptr;
        m_world.m_pPendingVictoryEvent = nullptr;
        m_world.m_bPostRaceResultsPending = false;
        const auto race = GRaceStatusView::Get();
        if (race.GetParameters() == event &&
            player == PlayerSimable() && race.FindRacer(player).IsValid() &&
            m_hooks.m_pNotifyRaceFinished) {
            DebugWrite("police victory dispatched through native player finish");
            m_hooks.m_pNotifyRaceFinished(player);
            // Open the verified native photo entry, then observe its actual
            // package lifetime before handing off to race results.
            const auto finishedRace = GRaceStatusView::Get();
            if (finishedRace.GetParameters() == event &&
                player == PlayerSimable() &&
                finishedRace.FindRacer(player).IsFinished()) {
                m_world.m_pVictoryPhotoEvent = event;
                m_world.m_bVictoryPhotoSeen = false;
                m_world.m_bPostRaceResultsPending = true;
                const bool queued = finishedRace.ShowWinningPostRaceScreen();
                if (!queued) m_world.m_pVictoryPhotoEvent = nullptr;
                else m_world.m_bVictoryPhotoSeen =
                    cpa::nfs::CFEngPackage("InGamePhotoMaster.fng").IsLoaded();
                DebugWrite(queued
                    ? "police victory PhotoFinish invoked; awaiting photo close"
                    : "police victory photo unavailable; results pending");
            } else {
                DebugWrite("police victory presentation skipped: finish changed race/player");
            }
        } else {
            DebugWrite("police victory discarded: race/player changed before HUD handoff");
        }
        return;
    }

    if (m_world.m_pVictoryPhotoEvent) {
        const auto race = GRaceStatusView::Get();
        if (race.GetParameters() != m_world.m_pVictoryPhotoEvent ||
            race.IsFreeroam() ||
            cpa::nfs::CFEngPackage("PostRace_Results.fng").IsLoaded()) {
            m_world.m_pVictoryPhotoEvent = nullptr;
            m_world.m_bVictoryPhotoSeen = false;
            m_world.m_bPostRaceResultsPending = false;
            return;
        }
        if (cpa::nfs::CFEngPackage("InGamePhotoMaster.fng").IsLoaded()) {
            m_world.m_bVictoryPhotoSeen = true;
            return;
        }
        // Queue acceptance is not proof that the package ever appeared.
        // Wait for a loaded -> unloaded transition, never a guessed delay.
        if (!m_world.m_bVictoryPhotoSeen) return;
        m_world.m_pVictoryPhotoEvent = nullptr;
        m_world.m_bVictoryPhotoSeen = false;
        DebugWrite("police victory PhotoFinish closed; opening native race results");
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
        static_cast<DWORD>(GetTickCount() - m_world.m_dwRaceDefeatMessageAt) < kRaceDefeatMessageDurationMs) {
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
        (GetAsyncKeyState(m_config.m_nPursuitKey) & cpa::platform::KeyDownMask) != 0;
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
        m_world.m_pCompletedPoliceRaceEvent = nullptr;
        m_race.GetRuntime().m_bFinishSuppressionLogged = false;
        m_race.GetRuntime().m_dwNextPursuit = now;
        static constexpr std::size_t kLineCapacity = 160;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "police race objective active: mode=%ld arrest all %ld racers",
            raceMode, roster.opponents);
        DebugWrite(line);
    }
    if (update.objectiveChanged) {
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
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
            std::numeric_limits<float>::max();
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
        m_race.GetRuntime().m_dwNextPursuit = now + kRacePursuitRetryMs;
        return false;
    }
    m_race.GetRuntime().m_dwNextPursuit =
        now + m_config.m_dwPursuitRequestCooldown;
    static constexpr std::size_t kLineCapacity = 192;
    char line[kLineCapacity]{};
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
    // SetActivelyRacing(false) disables PoliceArrestRaceActive before the
    // car necessarily leaves the finish trigger. Keep the published result
    // authoritative even after the objective/controller has been reset.
    // Approved victory uses the original trampoline directly at HUD handoff.
    if (m_world.m_pCompletedPoliceRaceEvent &&
        m_world.m_pCompletedPoliceRaceEvent == RaceParameters()) {
        DebugWrite("ignored late finish notification for completed police race");
        return 0;
    }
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
