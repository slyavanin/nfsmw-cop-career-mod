#include "race/race_component.hpp"
#include "nfs/game.hpp"
#include "nfs/mw05/types.hpp"

#include "audio/audio_component.hpp"
#include "career/career_component.hpp"
#include "core/code_patch.hpp"
#include "core/constants/numeric_constants.hpp"
#include "core/constants/platform_constants.hpp"
#include "core/game_memory.hpp"
#include "core/logger.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "nfs/feng_package.hpp"
#include "nfs/hud_widgets.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/race_status.hpp"
#include "pursuit/constants/pursuit_constants.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/pursuit_component.hpp"
#include "pursuit/targeting_component.hpp"
#include "pursuit/types/pursuit_target.hpp"
#include "race/constants/race_constants.hpp"
#include "race/police_race_controller.hpp"
#include "runtime/types/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <limits>

namespace cpa::runtime
{
using PursuitTargetContext = PursuitTarget;
using nfs::CHudWidgetArray;
using nfs::GRaceStatusView;
using nfs::IPursuitView;

using namespace cpa::hooks;

RaceComponent::RaceComponent(
    void (*log)(const char*),
    const SPoliceConfiguration& config,
    const SPoliceHookState& hooks,
    AudioComponent& audio,
    CareerComponent& career,
    PursuitComponent& pursuit,
    TargetingComponent& targeting
) :
    m_log(log),
    m_config(config),
    m_hooks(hooks),
    m_audioComponent(audio),
    m_careerComponent(career),
    m_pursuitComponent(pursuit),
    m_targetingComponent(targeting)
{
}

bool RaceComponent::RaceIsActive()
{
    return g_pGame->GetRaceStatus().IsRacing();
}

native::GRaceParameters* RaceComponent::RaceParameters()
{
    return g_pGame->GetRaceStatus().GetParameters();
}

bool RaceComponent::PoliceArrestRaceActive()
{
    // Callers establish police-player mode separately. Its race outcome
    // must not depend on Rework's pursuit-race switch: otherwise the
    // installed knockout/finish guards pass PlayerCar to the stock script
    // and the arrest objective never runs (pursuitRaces=0, require=1).
    // Keep protection and objective completion behind the same boundary.
    return RaceIsActive();
}

bool RaceComponent::PoliceRaceFeaturesEnabled()
{
    return RaceIsActive() && m_config.m_bReworkPursuitRacesEnabled;
}

bool RaceComponent::IsResolvedRaceOpponent(native::ISimable* racerSimable)
{
    native::GRaceParameters* const event = RaceParameters();
    return m_race.IsArrestedOpponent(event, racerSimable) || m_race.IsFinishedOpponent(event, racerSimable);
}

bool RaceComponent::RacerInfoAllowsTarget(native::ISimable* simable)
{
    const GRaceStatusView race = g_pGame->GetRaceStatus();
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

void RaceComponent::ShowPendingPostRaceResults(CHudWidgetArray& hud)
{
    if (m_raceState.m_bBossBriefingPending && !m_raceState.m_bPostRaceResultsPending)
    {
        m_raceState.m_bBossBriefingPending = !hud.GetGenericMessage().RequestLocalized(
        "ARREST THE SUSPECT BEFORE THE FINISH LINE.", L"Задержите подозреваемого до финиша.", 1
        );
    }
    if (!m_raceState.m_bPostRaceResultsPending)
    {
        return;
    }

    if (m_raceState.m_eBossResult != BossOperationResult::None)
    {
        const auto race = g_pGame->GetRaceStatus();
        if (race.GetParameters() != m_raceState.m_pCompletedPoliceRaceEvent || race.IsLoading() || race.IsFreeroam())
        {
            m_raceState.m_bPostRaceResultsPending = false;
            m_raceState.m_eBossResult = BossOperationResult::None;
            return;
        }
        if (m_audioComponent.IsGameAudioPaused())
        {
            return;
        }
        const DWORD now = GetTickCount();
        if (!m_raceState.m_bBossResultShown)
        {
            const char* english = "SUSPECT IN CUSTODY. OPERATION COMPLETE.";
            const wchar_t* russian = L"Подозреваемый задержан. Операция завершена.";
            switch (m_raceState.m_eBossResult)
            {
            case BossOperationResult::Escaped:
                english = "SUSPECT EVADED. OPERATION FAILED.";
                russian = L"Подозреваемый скрылся. Операция провалена.";
                break;
            case BossOperationResult::UnitDisabled:
                english = "PATROL VEHICLE DISABLED. OPERATION FAILED.";
                russian = L"Патрульный автомобиль выведен из строя. Операция провалена.";
                break;
            default:
                break;
            }
            if (!hud.GetGenericMessage().RequestLocalized(english, russian, std::numeric_limits<int>::max()))
            {
                return;
            }
            m_raceState.m_bBossResultShown = true;
            m_raceState.m_dwBossResultAt = now;
            return;
        }
        if (now - m_raceState.m_dwBossResultAt < 5000u)
        {
            return;
        }
        // Commit happened once in FinalizePoliceRace. Never recalculate the
        // result or replay awards when the frontend transition needs a retry.
        if (race.LeavePoliceOperation())
        {
            m_raceState.m_bPostRaceResultsPending = false;
            m_log("police boss operation: return to patrol requested; native rival standings bypassed");
        }
        else if (!m_raceState.m_bBossExitFailureLogged)
        {
            m_raceState.m_bBossExitFailureLogged = true;
            m_log("police boss operation: native exit unavailable; result retained");
        }
        return;
    }

    if (m_raceState.m_pPendingVictoryPlayer)
    {
        native::ISimable* player = m_raceState.m_pPendingVictoryPlayer;
        native::GRaceParameters* event = m_raceState.m_pPendingVictoryEvent;
        m_raceState.m_pPendingVictoryPlayer = nullptr;
        m_raceState.m_pPendingVictoryEvent = nullptr;
        m_raceState.m_bPostRaceResultsPending = false;
        const auto race = g_pGame->GetRaceStatus();
        if (race.GetParameters() == event && player == m_pursuitComponent.PlayerSimable() && race.FindRacer(player).
            IsValid() && m_hooks.m_pNotifyRaceFinished)
        {
            if (m_raceState.m_nBossOpponentBin && !race.PublishPoliceResult(player, true))
            {
                m_raceState.m_pPendingVictoryPlayer = player;
                m_raceState.m_pPendingVictoryEvent = event;
                m_raceState.m_bPostRaceResultsPending = true;
                return;
            }
            if (!m_raceState.m_bVictoryFinishNotified)
            {
                m_raceState.m_bVictoryFinishNotified = true;
                m_log("police victory dispatched through native player finish");
                m_hooks.m_pNotifyRaceFinished(player);
            }
            if (m_raceState.m_nBossOpponentBin && race.GetParameters() == event)
            {
                if (!race.EnsureBlacklistRaceWin(player))
                {
                    if (!m_raceState.m_bBossExitFailureLogged)
                    {
                        m_raceState.m_bBossExitFailureLogged = true;
                        m_log(
                        "police boss victory deferred: native event win flag is missing; finish/rewards will not be "
                        "replayed"
                        );
                    }
                    m_raceState.m_pPendingVictoryPlayer = player;
                    m_raceState.m_pPendingVictoryEvent = event;
                    m_raceState.m_bPostRaceResultsPending = true;
                    return;
                }
                m_log("police boss victory: native event win flag verified before PhotoFinish");
            }
            // Complete the actual boss activity so the owning scenario can
            // select its next event and run the post-race presentation.
            const auto finishedRace = g_pGame->GetRaceStatus();
            if (finishedRace.GetParameters() == event && player == m_pursuitComponent.PlayerSimable() && finishedRace.
                FindRacer(player).IsFinished())
            {
                m_raceState.m_pVictoryPhotoEvent = event;
                m_raceState.m_bVictoryPhotoSeen = false;
                m_raceState.m_bPostRaceResultsPending = true;
                std::uint32_t queuedActivityKey = 0u;
                const bool queued = m_raceState.m_nBossOpponentBin
                    ? finishedRace.QueueBossRaceVictory(player, queuedActivityKey)
                    : finishedRace.ShowWinningPostRaceScreen();
                if (!queued)
                {
                    m_raceState.m_pVictoryPhotoEvent = nullptr;
                    if (m_raceState.m_nBossOpponentBin)
                    {
                        m_raceState.m_pPendingVictoryPlayer = player;
                        m_raceState.m_pPendingVictoryEvent = event;
                        if (!m_raceState.m_bBossExitFailureLogged)
                        {
                            m_raceState.m_bBossExitFailureLogged = true;
                            m_log("police boss post-race entry unavailable; victory retained for retry");
                        }
                        return;
                    }
                }
                else
                {
                    m_raceState.m_bVictoryPhotoSeen = nfs::CFEngPackage("InGamePhotoMaster.fng").IsLoaded();
                }
                if (queued && m_raceState.m_nBossOpponentBin)
                {
                    char line[160]{};
                    std::snprintf(
                        line, sizeof(line),
                        "police boss placement queued: activity=%08X player=%p rank=1; awaiting native event transition",
                        static_cast<unsigned int>(queuedActivityKey), player
                    );
                    m_log(line);
                    return;
                }
                m_log(
                    queued
                        ? "police victory PhotoFinish invoked; awaiting photo close"
                        : "police victory photo unavailable; results pending"
                );
            }
            else
            {
                m_log("police victory presentation skipped: finish changed race/player");
            }
        }
        else
        {
            m_log("police victory discarded: race/player changed before HUD handoff");
        }
        return;
    }

    if (m_raceState.m_pVictoryPhotoEvent)
    {
        const auto race = g_pGame->GetRaceStatus();
        if (race.GetParameters() != m_raceState.m_pVictoryPhotoEvent || race.IsFreeroam() ||
            (m_raceState.m_nBossOpponentBin && race.IsLoading()) || nfs::CFEngPackage(
                "PostRace_Results.fng"
            ).IsLoaded())
        {
            if (m_raceState.m_nBossOpponentBin)
            {
                m_log("police boss post-race handoff: native event transition observed");
            }
            m_raceState.m_pVictoryPhotoEvent = nullptr;
            m_raceState.m_bVictoryPhotoSeen = false;
            m_raceState.m_bPostRaceResultsPending = false;
            return;
        }
        if (nfs::CFEngPackage("InGamePhotoMaster.fng").IsLoaded())
        {
            m_raceState.m_bVictoryPhotoSeen = true;
            return;
        }
        // Queue acceptance is not proof that the package ever appeared.
        // Wait for a loaded -> unloaded transition, never a guessed delay.
        if (!m_raceState.m_bVictoryPhotoSeen)
        {
            return;
        }
        if (m_raceState.m_nBossOpponentBin)
        {
            // Closing either package is not completion. The native script
            // must load the selected event or leave racing mode. Keep the
            // handoff pending until that transition is observed above.
            return;
        }
        m_raceState.m_pVictoryPhotoEvent = nullptr;
        m_raceState.m_bVictoryPhotoSeen = false;
        m_log("police victory PhotoFinish closed; opening native race results");
    }

    if (m_raceState.m_bRaceDefeatMessagePending)
    {
        m_raceState.m_bRaceDefeatMessagePending = false;
        m_raceState.m_bRaceDefeatMessageShown = hud.GetGenericMessage().RequestPoliceRaceDefeat();
        m_raceState.m_dwRaceDefeatMessageAt = GetTickCount();
        if (!m_raceState.m_bRaceDefeatMessageShown)
        {
            m_log("police defeat HUD message unavailable; opening results");
        }
    }
    if (m_raceState.m_bRaceDefeatMessageShown && GetTickCount() - m_raceState.m_dwRaceDefeatMessageAt <
        kRaceDefeatMessageDurationMs)
    {
        return;
    }
    m_raceState.m_bRaceDefeatMessageShown = false;

    // Clear first: EShowResults changes the frontend package immediately
    // and may prevent this HUD widget from receiving another tick.
    m_raceState.m_bPostRaceResultsPending = false;
    const bool shown = g_pGame->GetRaceStatus().ShowPostRaceResults();
    m_log(shown ? "native PostRace_Results frontend opened" : "failed to construct native EShowResults event");
}

bool RaceComponent::UpdatePoliceRaceObjective(native::IVehicle* playerVehicle, native::ISimable* playerSimable, DWORD now)
{
    // Observe the edge even while joining/active or paused: holding H
    // must not start another pursuit when the current target disappears.
    const bool keyDown = (GetAsyncKeyState(m_config.m_nPursuitKey) & platform::KeyDownMask) != 0;
    const bool keyPressed = keyDown && !m_pursuitComponent.Pursuit().GetDetection().m_bPursuitKeyWasDown;
    m_pursuitComponent.Pursuit().GetDetection().m_bPursuitKeyWasDown = keyDown;
    const bool raceActive = PoliceArrestRaceActive();
    const int nativeRaceMode = raceActive ? CurrentRaceType() : -1;
    const int raceMode = raceActive
                             ? (nativeRaceMode >= 0 ? nativeRaceMode : static_cast<int>(PoliceRaceMode::NativeOther))
                             : -1;
    if (raceActive && !g_pGame->GetRaceStatus().GetBlacklistOpponentBin())
    {
        ResolveLastKnockoutRacer(playerSimable);
    }
    const PoliceRaceRoster roster = ReadPoliceRaceRoster(playerSimable);

    // Clear a failed join after its feedback interval; retrying still
    // requires a fresh key press, just like the initial pursuit.
    bool joinRetryBlocked = false;
    if (m_pursuitComponent.Pursuit().GetSession().HasJoinFailed())
    {
        joinRetryBlocked = static_cast<LONG>(m_pursuitComponent.Pursuit().JoinFailureUntil() - now) > 0;
        if (!joinRetryBlocked)
        {
            m_pursuitComponent.Pursuit().GetSession().Reset();
            m_pursuitComponent.Pursuit().JoinFailureUntil() = 0;
        }
    }

    native::ISimable* pursuitTarget = m_pursuitComponent.Pursuit().GetSession().activeTarget;
    if (IsResolvedRaceOpponent(pursuitTarget))
    {
        // A finish notification is authoritative even when
        // GRacerInfo::mFinishedRacing is published later in the frame.
        // End only this unit's pursuit; the police race remains active
        // and will select another unresolved opponent.
        m_pursuitComponent.Pursuit().PendingVehicle().Exchange(nullptr);
        m_pursuitComponent.Pursuit().RequestInFlightVehicle() = nullptr;
        m_pursuitComponent.DetachPlayerFromPursuit();
        m_pursuitComponent.ResetBustedAiStopState();
        m_pursuitComponent.Pursuit().FocusTarget() = nullptr;
        m_pursuitComponent.Pursuit().NextRetargetTime() = 0;
        m_race.GetRuntime().m_dwNextPursuit = now + m_config.m_dwPursuitRequestCooldown;
        m_log("finished racer detached from police pursuit; " "race objective continues");
    }

    native::IPursuit* pursuit = m_pursuitComponent.Pursuit().GetSession().activePursuit;
    PoliceRacePursuitState pursuitState = PoliceRacePursuitState::None;
    if (m_pursuitComponent.Pursuit().GetSession().IsActive() && IPursuitView(pursuit).IsValid())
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
        m_raceState.m_pCompletedPoliceRaceEvent = nullptr;
        m_raceState.m_bVictoryFinishNotified = false;
        m_raceState.m_nBossOpponentBin = g_pGame->GetRaceStatus().GetBlacklistOpponentBin();
        m_raceState.m_eBossResult = BossOperationResult::None;
        m_raceState.m_bBossResultShown = false;
        m_raceState.m_bBossExitFailureLogged = false;
        m_raceState.m_bBossBriefingPending = m_raceState.m_nBossOpponentBin != 0;
        m_race.GetRuntime().m_bFinishSuppressionLogged = false;
        m_race.GetRuntime().m_dwNextPursuit = now;
        static constexpr std::size_t kLineCapacity = 160;
        char line[kLineCapacity]{};
        wsprintfA(line, "police race objective active: mode=%ld arrest all %ld racers", raceMode, roster.opponents);
        m_log(line);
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
        m_log(line);
    }
    if (
    m_raceState.m_nBossOpponentBin &&
    (m_raceState.m_eBossResult != BossOperationResult::None || g_pGame->GetRaceStatus().FindRacer(playerSimable).IsDisabled()))
    {
        if (m_raceState.m_eBossResult == BossOperationResult::None)
        {
            m_raceState.m_eBossResult = BossOperationResult::UnitDisabled;
        }
        FinalizePoliceRace(playerSimable, false);
        return true;
    }
    if (update.finalizeVictory || update.finalizeFailure)
    {
        FinalizePoliceRace(playerSimable, update.finalizeVictory);
        return true;
    }
    if (m_audioComponent.IsGameAudioPaused() || joinRetryBlocked || !m_race.GetRules().IsRunning() || m_pursuitComponent
        .Pursuit().GetSession().IsJoining() || m_pursuitComponent.Pursuit().GetSession().IsActive() || IPursuitView(
            m_pursuitComponent.Pursuit().NativePursuit()
        ).IsValid() || static_cast<LONG>(m_race.GetRuntime().m_dwNextPursuit - now) > 0)
    {
        return false;
    }

    PursuitTargetContext* target = m_targetingComponent.FindPursuitTarget(m_pursuitComponent.Pursuit().FocusTarget());
    if (target && !m_targetingComponent.IsSelectablePursuitTarget(*target, true))
    {
        target = nullptr;
        m_pursuitComponent.Pursuit().FocusTarget() = nullptr;
    }
    if (!target && m_pursuitComponent.Pursuit().TargetCount() > 0)
    {
        float nearest = std::numeric_limits<float>::max();
        for (int index = 0; index < m_pursuitComponent.Pursuit().TargetCount(); ++index)
        {
            if (!m_targetingComponent.IsSelectablePursuitTarget(m_pursuitComponent.Pursuit().GetTargets()[index], true))
            {
                continue;
            }
            if (m_pursuitComponent.Pursuit().GetTargets()[index].distanceToPlayerSquared < nearest)
            {
                nearest = m_pursuitComponent.Pursuit().GetTargets()[index].distanceToPlayerSquared;
                target = &m_pursuitComponent.Pursuit().GetTargets()[index];
            }
        }
    }
    if (!target)
    {
        return false;
    }

    m_pursuitComponent.Pursuit().FocusTarget() = target->simable;
    if (!keyPressed && !m_raceState.m_nBossOpponentBin)
    {
        return false;
    }
    if (!m_targetingComponent.DispatchNativeCopToSpeedingRacer(playerVehicle, playerSimable, *target))
    {
        m_race.GetRuntime().m_dwNextPursuit = now + kRacePursuitRetryMs;
        return false;
    }
    m_race.GetRuntime().m_dwNextPursuit = now + m_config.m_dwPursuitRequestCooldown;
    static constexpr std::size_t kLineCapacity = 192;
    char line[kLineCapacity]{};
    wsprintfA(
    line,
    "police race pursuit dispatched: source=%s target=%p race=%ld unit=%p",
    m_raceState.m_nBossOpponentBin ? "warrant" : "pursuit key",
    target->simable,
    target->raceIndex + 1,
    playerVehicle
    );
    m_log(line);
    return false;
}

void RaceComponent::OnKnockoutRacer(native::ISimable* racerSimable)
{
    native::ISimable* player = nullptr;
    if (!m_race.GetRuntime().m_bResolutionInProgress && PoliceArrestRaceActive() && m_pursuitComponent.PolicePlayerMode(
            nullptr,
            &player
        ) && (!racerSimable || racerSimable == player))
    {
        // This script function also stops the vehicle and sends event 3.
        // Clearing GRacerInfo::mKnockedOut afterwards is too late.
        return;
    }
    m_hooks.m_pKnockoutRacer(racerSimable);
}

int RaceComponent::OnNotifyRaceFinished(native::ISimable* racerSimable)
{
    if (!m_hooks.m_pNotifyRaceFinished)
    {
        return 0;
    }
    // SetActivelyRacing(false) disables PoliceArrestRaceActive before the
    // car necessarily leaves the finish trigger. Keep the published result
    // authoritative even after the objective/controller has been reset.
    // Approved victory uses the original trampoline directly at HUD handoff.
    if (m_raceState.m_pCompletedPoliceRaceEvent && m_raceState.m_pCompletedPoliceRaceEvent == RaceParameters())
    {
        m_log("ignored late finish notification for completed police race");
        return 0;
    }
    native::ISimable* playerSimable = nullptr;
    if (m_race.GetRuntime().m_bResolutionInProgress || !PoliceArrestRaceActive() || !m_pursuitComponent.
        PolicePlayerMode(nullptr, &playerSimable))
    {
        return m_hooks.m_pNotifyRaceFinished(racerSimable);
    }
    // Native null means PlayerCar, not an unrelated participant.
    if (!racerSimable || racerSimable == playerSimable)
    {
        if (!m_race.GetRuntime().m_bFinishSuppressionLogged)
        {
            m_log("ignored PlayerCar finish in police race; arrest objective remains active");
            m_race.GetRuntime().m_bFinishSuppressionLogged = true;
        }
        return 0;
    }
    const auto race = g_pGame->GetRaceStatus();
    const auto racer = race.FindRacer(racerSimable);
    if (!racer.IsValid())
    {
        return m_hooks.m_pNotifyRaceFinished(racerSimable);
    }
    if (racer.IsBusted() || m_race.IsArrestedOpponent(race.GetParameters(), racerSimable))
    {
        return 0;
    }
    if (m_race.AddFinishedOpponent(race.GetParameters(), racerSimable))
    {
        racer.PublishFinished();
        m_log("racer finished; removed from police targets; objective continues");
    }
    // The original sends event 4 to the racing script, which can eliminate
    // the last PlayerCar or end the event before the arrest controller runs.
    return 0;
}

int RaceComponent::CurrentRaceType()
{
    return g_pGame->GetRaceStatus().GetRaceType();
}

bool RaceComponent::IsRaceOpponent(native::ISimable* racerSimable, native::ISimable* playerSimable)
{
    if (!racerSimable || racerSimable == playerSimable)
    {
        return false;
    }
    return g_pGame->GetRaceStatus().ContainsRacer(racerSimable);
}

PoliceRaceRoster RaceComponent::ReadPoliceRaceRoster(native::ISimable* playerSimable)
{
    PoliceRaceRoster roster{};
    const GRaceStatusView race = g_pGame->GetRaceStatus();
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

void RaceComponent::FinalizePoliceRace(native::ISimable* playerSimable, bool victory)
{
    // A successful arrest uses the ordinary native rival-series victory.
    // Only failures retain the police notice and return-to-patrol path.
    const bool bossOperation = m_raceState.m_nBossOpponentBin != 0 && !victory;
    if (bossOperation && !g_pGame->GetRaceStatus().CanLeavePoliceOperation())
    {
        if (!m_raceState.m_bBossExitFailureLogged)
        {
            m_raceState.m_bBossExitFailureLogged = true;
            m_log("police boss operation finalization deferred: unsupported native exit");
        }
        return;
    }
    if (
    !GameMemory::IsReadable(playerSimable) || !g_pGame->GetRaceStatus().FindRacer(playerSimable).IsValid() ||
    m_race.GetRuntime().m_bResolutionInProgress || !m_race.GetRules().IsRunning() ||
    (victory && !bossOperation && !m_hooks.m_pNotifyRaceFinished))
    {
        return;
    }

    if (victory)
    {
        m_pursuitComponent.PursuitContinuation().Reset();
    }
    else
    {
        m_targetingComponent.SuspendPoliceRacePursuit(EPolicePursuitTransitionReason::RaceCompleted, GetTickCount());
    }
    m_pursuitComponent.Lifecycle().SetRaceActive(false);
    m_pursuitComponent.Lifecycle().Suspend();
    m_audioComponent.StopPolicePursuitMusic(true);
    if (m_pursuitComponent.Pursuit().GetSession().IsActive() || m_pursuitComponent.Pursuit().GetSession().IsJoining() ||
        IPursuitView(m_pursuitComponent.Pursuit().NativePursuit()).IsValid())
    {
        m_pursuitComponent.DetachPlayerFromPursuit();
    }
    if (!victory)
    {
        m_pursuitComponent.Pursuit().GetRadio().Clear();
    }
    m_pursuitComponent.Pursuit().GetBullhorn().Clear();
    m_audioComponent.UpdatePlayerPoliceLights(m_pursuitComponent.Player().GetLights().m_pVehicle, false);

    m_race.GetRuntime().m_bResolutionInProgress = true;

    // Publish arrested opponents into GRaceStatus without re-entering the
    // finish-line function with a Simable already transitioned by
    // CommitRacerBust. The latter queues an invalid asynchronous frontend
    // operation and crashes after this function returns.
    int publishedArrests = 0;
    int publishedFinishers = 0;
    const GRaceStatusView raceStatus = g_pGame->GetRaceStatus();
    // Native bust flags can arrive before our active-pursuit callback.
    // Publish the same roster that the objective used to decide victory.
    for (int index = 0; index < raceStatus.GetRacerCount(); ++index)
    {
        const auto racer = raceStatus.GetRacer(index);
        native::ISimable* simable = racer.GetSimable();
        if (!simable || simable == playerSimable)
        {
            continue;
        }
        if (racer.IsBusted() || m_race.IsArrestedOpponent(raceStatus.GetParameters(), simable))
        {
            m_race.AddArrestedOpponent(raceStatus.GetParameters(), simable);
            if (racer.PublishBustedDidNotFinish())
            {
                if (m_raceState.m_nBossOpponentBin)
                {
                    // The native comparator prioritizes Finished before
                    // busted/DNF. An arrested boss must remain unfinished.
                    racer.PublishDidNotFinish();
                }
                ++publishedArrests;
            }
        }
    }
    for (int index = 0; index < m_race.GetFinishedOpponentCount(); ++index)
    {
        native::ISimable* finisher = m_race.GetFinishedOpponent(index);
        const auto racer = raceStatus.FindRacer(finisher);
        if (racer.PublishFinished())
        {
            ++publishedFinishers;
        }
    }
    // Every victory, including a boss arrest, passes through the player
    // finish notifier to credit the native event and rival series.
    // The ordinary winning post-race flow is a separate script action,
    // dispatched afterwards at HUD handoff. Busted opponents must never enter
    // the finish notifier.
    const bool directResult = bossOperation || !victory;
    // Keep PlayerCar unfinished in a boss operation. Publishing Finished
    // would let AllRacersDone enter the stock standings during our notice.
    const bool playerPublished =
    bossOperation || (directResult && raceStatus.PublishPoliceResult(playerSimable, victory));
    const bool raceClosed = directResult && playerPublished && raceStatus.SetActivelyRacing(false);
    if (directResult && !raceClosed)
    {
        m_race.GetRuntime().m_bResolutionInProgress = false;
        m_log("police result publication failed; completion deferred");
        return;
    }
    m_raceState.m_pCompletedPoliceRaceEvent = raceStatus.GetParameters();
    m_raceState.m_pPendingVictoryPlayer = victory && !bossOperation ? playerSimable : nullptr;
    m_raceState.m_pPendingVictoryEvent = victory && !bossOperation ? raceStatus.GetParameters() : nullptr;

    if (bossOperation && m_raceState.m_eBossResult == BossOperationResult::None)
    {
        m_raceState.m_eBossResult = victory ? BossOperationResult::Arrested : BossOperationResult::Escaped;
    }
    m_raceState.m_bBossBriefingPending = false;
    PoliceCampaignResult campaignResult{};
    if (m_careerComponent.PoliceCareerMenu().HasActivePoliceCareer())
    {
        const int arrestedCount = m_race.GetRules().ArrestedCount();
        const int escapedCount = m_race.GetFinishedOpponentCount();
        campaignResult = m_careerComponent.PoliceCareerProfile().RecordRaceResult(
        victory,
        static_cast<std::uint8_t>(std::min(std::max(arrestedCount, 0), kMaximumCampaignResultCount)),
        static_cast<std::uint8_t>(std::min(std::max(escapedCount, 0), kMaximumCampaignResultCount)),
        victory ? raceStatus.GetCareerCashReward() : 0u,
        static_cast<std::uint8_t>(m_raceState.m_nBossOpponentBin)
        );
        if (campaignResult.bChanged)
        {
            static constexpr std::size_t kCampaignLineCapacity = 320;
            char campaignLine[kCampaignLineCapacity]{};
            wsprintfA(
                campaignLine,
                "Police Career result committed: victory=%ld " "case=%u operation=%u regular=%ld warrant=%ld "
                "caseClosed=%ld campaignComplete=%ld " "experienceAwarded=%lu nextCaseBin=%u",
                victory ? 1L : 0L,
                static_cast<unsigned>(campaignResult.nCaseIndex),
                static_cast<unsigned>(campaignResult.nOperationIndex),
                campaignResult.bRegularOperationCompleted ? 1L : 0L,
                campaignResult.bWarrantCompleted ? 1L : 0L,
                campaignResult.bCaseClosed ? 1L : 0L,
                campaignResult.bCampaignCompleted ? 1L : 0L,
                static_cast<unsigned long>(campaignResult.nAwardedExperience),
                static_cast<unsigned>(campaignResult.nNewCurrentBin)
            );
            m_log(campaignLine);
        }
    }
    m_raceState.m_bRaceDefeatMessagePending = !victory && !bossOperation;
    m_raceState.m_bRaceDefeatMessageShown = false;
    m_raceState.m_dwRaceDefeatMessageAt = 0;
    m_raceState.m_bPostRaceResultsPending = true;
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
    "police %s objective finalized: "
    "player=%p nativeVictoryPending=%ld "
    "playerPublished=%ld raceClosed=%ld "
    "publishedArrests=%ld publishedFinishers=%ld "
    "arrested=%ld/%ld",
    victory ? "victory" : "failure",
    playerSimable,
    victory && !bossOperation ? 1L : 0L,
    playerPublished ? 1L : 0L,
    raceClosed ? 1L : 0L,
    publishedArrests,
    publishedFinishers,
    m_race.GetRules().ArrestedCount(),
    m_race.GetRules().OpponentCount()
    );
    m_log(line);
}

void RaceComponent::ResolveLastKnockoutRacer(native::ISimable* playerSimable)
{
    const auto race = g_pGame->GetRaceStatus();
    if (!race.IsRaceTimerRunning() || !race.FindRacer(playerSimable).IsValid())
    {
        return;
    }

    native::ISimable* survivor = nullptr;
    bool hasKnockedOutOpponent = false;
    for (int index = 0; index < race.GetRacerCount(); ++index)
    {
        const auto racer = race.GetRacer(index);
        if (!racer.IsValid())
        {
            return;
        }
        native::ISimable* simable = racer.GetSimable();
        if (simable == playerSimable)
        {
            continue;
        }
        // Use actual knockout flags, not a guessed/custom race-type enum.
        // A race with only one opponent must not finish at its start.
        hasKnockedOutOpponent |= racer.IsKnockedOut();
        if (racer.IsEliminated() || IsResolvedRaceOpponent(simable))
        {
            continue;
        }
        if (!simable || survivor)
        {
            return;
        }
        survivor = simable;
    }
    if (!hasKnockedOutOpponent || !survivor)
    {
        return;
    }

    // PlayerCar remains immune to knockout, but is not a racing opponent.
    // Publish through the police finish adapter: the original script
    // would still count PlayerCar and wait for another elimination.
    OnNotifyRaceFinished(survivor);
}
} // namespace cpa::runtime
