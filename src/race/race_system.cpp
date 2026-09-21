#include "race/race_system.hpp"
#include "game/game.hpp"
#include "platform/mw05/types.hpp"

#include "audio/sound_system.hpp"
#include "career/career_system.hpp"
#include "platform/code_patch.hpp"
#include "core/numeric_constants.hpp"
#include "platform/platform_constants.hpp"
#include "platform/game_memory.hpp"
#include "platform/logger.hpp"
#include "game/game_hooks.hpp"
#include "game/police_hook_state.hpp"
#include "frontend/feng_package.hpp"
#include "hud/hud_widgets.hpp"
#include "pursuit/pursuit.hpp"
#include "race/race_status.hpp"
#include "pursuit/pursuit_constants.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/pursuit_system.hpp"
#include "pursuit/targeting_component.hpp"
#include "pursuit/pursuit_target.hpp"
#include "race/race_constants.hpp"
#include "race/police_race_controller.hpp"
#include "race/police_race_results.hpp"
#include "game/police_configuration.hpp"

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

void CRaceSystem::ShowPendingPostRaceResults(CHudWidgetArray& hud)
{
    if (m_raceState.m_bBossBriefingPending && !m_raceState.m_bPostRaceResultsPending)
    {
        m_raceState.m_bBossBriefingPending = !hud.GetGenericMessage().RequestLocalized(
            "ARREST THE SUSPECT BEFORE THE FINISH LINE.",
            L"Задержите подозреваемого до финиша.",
            1
        );
    }
    if (!m_raceState.m_bPostRaceResultsPending)
    {
        return;
    }

    if (m_raceState.m_eBossResult != BossOperationResult::None)
    {
        const auto race = GetStatus();
        if (race.GetParameters() != m_raceState.m_pCompletedPoliceRaceEvent || g_pGame->pWorld->IsLoading() || race.
            IsFreeroam())
        {
            m_raceState.m_bPostRaceResultsPending = false;
            m_raceState.m_eBossResult = BossOperationResult::None;
            return;
        }
        if (g_pGame->pSound->IsGameAudioPaused())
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
        if (race.NotifyRaceAbandoned())
        {
            m_raceState.m_bPostRaceResultsPending = false;
            g_pGame->pPlatform->LogMessage(
                "police boss operation: return to patrol requested; native rival standings bypassed"
            );
        }
        else if (!m_raceState.m_bBossExitFailureLogged)
        {
            m_raceState.m_bBossExitFailureLogged = true;
            g_pGame->pPlatform->LogMessage("police boss operation: native exit unavailable; result retained");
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
        const auto race = GetStatus();
        if (race.GetParameters() == event && player == g_pGame->pPlayer->GetSimable().GetNativeObject() && race.
            FindRacer(player).IsValid() && g_pGame->pPlatform->Hooks().m_pNotifyRaceFinished)
        {
            const bool arrestQuota = CurrentObjective().requiredArrests > 0 && !race.GetBlacklistOpponentBin();
            if ((m_raceState.m_nBossOpponentBin || arrestQuota) && !PoliceRaceResults::Publish(race, player, true))
            {
                m_raceState.m_pPendingVictoryPlayer = player;
                m_raceState.m_pPendingVictoryEvent = event;
                m_raceState.m_bPostRaceResultsPending = true;
                return;
            }
            if (!m_raceState.m_bVictoryFinishNotified)
            {
                m_raceState.m_bVictoryFinishNotified = true;
                g_pGame->pPlatform->LogMessage("police victory dispatched through native player finish");
                g_pGame->pPlatform->Hooks().m_pNotifyRaceFinished(player);
            }
            // Native finish processing may rank escaped racers ahead of us.
            // Restore the arrest-based result before opening the results UI.
            if (arrestQuota && race.GetParameters() == event && player == g_pGame->pPlayer->GetSimable().
                GetNativeObject() && !PoliceRaceResults::Publish(race, player, true))
            {
                m_raceState.m_pPendingVictoryPlayer = player;
                m_raceState.m_pPendingVictoryEvent = event;
                m_raceState.m_bPostRaceResultsPending = true;
                return;
            }
            const bool needsCareerWin = m_raceState.m_nBossOpponentBin || (
                                            arrestQuota && race.GetContext() == nfs::RaceContext::Career);
            if (needsCareerWin && race.GetParameters() == event && player == g_pGame->pPlayer->GetSimable().
                GetNativeObject())
            {
                // PhotoFinish and published rankings do not themselves record
                // completion in the native career event database.
                if (!PoliceRaceResults::EnsureCareerWin(race, player))
                {
                    if (!m_raceState.m_bBossExitFailureLogged)
                    {
                        m_raceState.m_bBossExitFailureLogged = true;
                        g_pGame->pPlatform->LogMessage(
                            "police career victory deferred: native event win flag is missing; finish/rewards will not be "
                            "replayed"
                        );
                    }
                    m_raceState.m_pPendingVictoryPlayer = player;
                    m_raceState.m_pPendingVictoryEvent = event;
                    m_raceState.m_bPostRaceResultsPending = true;
                    return;
                }
                g_pGame->pPlatform->LogMessage(
                    "police career victory: native event win flag verified before PhotoFinish"
                );
            }
            // Complete the actual boss activity so the owning scenario can
            // select its next event and run the post-race presentation.
            const auto finishedRace = GetStatus();
            if (finishedRace.GetParameters() == event && player == g_pGame->pPlayer->GetSimable().GetNativeObject() &&
                finishedRace.FindRacer(player).IsFinished())
            {
                m_raceState.m_pVictoryPhotoEvent = event;
                m_raceState.m_bVictoryPhotoSeen = false;
                m_raceState.m_bPostRaceResultsPending = true;
                std::uint32_t queuedActivityKey = 0u;
                const bool queued = m_raceState.m_nBossOpponentBin
                                        ? PoliceRaceResults::QueueBossVictory(finishedRace, player, queuedActivityKey)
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
                            g_pGame->pPlatform->LogMessage(
                                "police boss post-race entry unavailable; victory retained for retry"
                            );
                        }
                        return;
                    }
                }
                else
                {
                    m_raceState.m_bVictoryPhotoSeen = g_pGame->pFrontend->GetPackage("InGamePhotoMaster.fng").
                                                               IsLoaded();
                }
                if (queued && m_raceState.m_nBossOpponentBin)
                {
                    char line[160]{};
                    std::snprintf(
                        line,
                        sizeof(line),
                        "police boss placement queued: activity=%08X player=%p rank=1; awaiting native event transition",
                        static_cast<unsigned int>(queuedActivityKey),
                        static_cast<void*>(player)
                    );
                    g_pGame->pPlatform->LogMessage(line);
                    return;
                }
                g_pGame->pPlatform->LogMessage(
                    queued
                        ? "police victory PhotoFinish invoked; awaiting photo close"
                        : "police victory photo unavailable; results pending"
                );
            }
            else
            {
                g_pGame->pPlatform->LogMessage("police victory presentation skipped: finish changed race/player");
            }
        }
        else
        {
            g_pGame->pPlatform->LogMessage("police victory discarded: race/player changed before HUD handoff");
        }
        return;
    }

    if (m_raceState.m_pVictoryPhotoEvent)
    {
        const auto race = GetStatus();
        if (race.GetParameters() != m_raceState.m_pVictoryPhotoEvent || race.IsFreeroam() || (
                m_raceState.m_nBossOpponentBin && g_pGame->pWorld->IsLoading()) || g_pGame->pFrontend->GetPackage(
                "PostRace_Results.fng"
            ).IsLoaded())
        {
            if (m_raceState.m_nBossOpponentBin)
            {
                g_pGame->pPlatform->LogMessage("police boss post-race handoff: native event transition observed");
            }
            m_raceState.m_pVictoryPhotoEvent = nullptr;
            m_raceState.m_bVictoryPhotoSeen = false;
            m_raceState.m_bPostRaceResultsPending = false;
            return;
        }
        if (g_pGame->pFrontend->GetPackage("InGamePhotoMaster.fng").IsLoaded())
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
        g_pGame->pPlatform->LogMessage("police victory PhotoFinish closed; opening native race results");
    }

    if (m_raceState.m_bRaceDefeatMessagePending)
    {
        m_raceState.m_bRaceDefeatMessagePending = false;
        m_raceState.m_bRaceDefeatMessageShown = hud.GetGenericMessage().RequestPoliceRaceDefeat();
        m_raceState.m_dwRaceDefeatMessageAt = GetTickCount();
        if (!m_raceState.m_bRaceDefeatMessageShown)
        {
            g_pGame->pPlatform->LogMessage("police defeat HUD message unavailable; opening results");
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
    const bool shown = GetStatus().ShowPostRaceResults();
    g_pGame->pPlatform->LogMessage(
        shown ? "native PostRace_Results frontend opened" : "failed to construct native EShowResults event"
    );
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
    if (m_raceState.m_pCompletedPoliceRaceEvent && m_raceState.m_pCompletedPoliceRaceEvent == RaceParameters())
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
    m_finishedVehicles = {};
}

void CRaceSystem::OnWorldUnloading()
{
    ClearFinishedVehicles();
    m_race.Reset();
    m_raceState = {};
    m_observedRaceEvent = nullptr;
    m_observedRacing = false;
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
    const auto releaseStop = g_pGame->pPlatform->Hooks().m_pVehicleForceStopOff;
    for (auto& entry : m_finishedVehicles)
    {
        const auto vehicle = g_pGame->pWorld->ResolveVehicle(entry.reference);
        if (vehicle.IsValid() && race.ContainsRacer(vehicle.GetSimable().GetNativeObject()))
        {
            entry = {};
            if (releaseStop)
            {
                releaseStop(vehicle.GetNativeObject(), game::vehicle_stop::ForceStop);
            }
        }
    }
    auto& pursuit = g_pGame->pPursuit->Pursuit();
    for (int i = 0; i < pursuit.TargetCount(); ++i)
    {
        auto& target = pursuit.GetTargets()[i];
        const auto vehicle = g_pGame->pWorld->ResolveVehicle(target.worldVehicle);
        if (!vehicle.IsValid() || !race.ContainsRacer(vehicle.GetSimable().GetNativeObject()))
        {
            continue;
        }
        const bool arrested = target.arrestedInFreeRoam;
        target.arrestedInFreeRoam = false;
        target.arrestStopApplied = false;
        target.arrestPhysicsApplied = false;
        target.arrestedAt = 0;
        target.nextArrestStopEnforcement = 0;
        target.despawnRequested = false;
        if (arrested && releaseStop)
        {
            releaseStop(vehicle.GetNativeObject(), game::vehicle_stop::ArrestedFreeRoam);
        }
    }
    m_race.Reset();
    m_raceState = {};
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
    for (auto& entry : m_finishedVehicles)
    {
        const auto vehicle = g_pGame->pWorld->ResolveVehicle(entry.reference);
        if (!vehicle.IsValid())
        {
            entry = {};
            continue;
        }
        if (entry.despawnRequested)
        {
            continue;
        }
        if (now - entry.finishedAt >= kFinishedVehicleDespawnDelayMs && vehicle.GetSimable().RequestDespawn())
        {
            entry.despawnRequested = true;
            g_pGame->pPlatform->LogMessage("finished racer queued for native despawn after 30 seconds");
            continue;
        }
        vehicle.ForceStopOn(game::vehicle_stop::ForceStop);
    }
}

bool CRaceSystem::IsStoppedFinishedVehicle(native::IVehicle* vehicle) const
{
    if (!vehicle)
    {
        return false;
    }
    for (const auto& entry : m_finishedVehicles)
    {
        if (g_pGame->pWorld->ResolveVehicle(entry.reference).GetNativeObject() == vehicle)
        {
            return true;
        }
    }
    return false;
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
    const bool keyPressed = keyDown && !g_pGame->pPursuit->Pursuit().GetDetection().m_bPursuitKeyWasDown;
    g_pGame->pPursuit->Pursuit().GetDetection().m_bPursuitKeyWasDown = keyDown;
    const bool raceActive = PoliceArrestRaceActive();
    const PoliceRaceRoster roster = ReadPoliceRaceRoster(playerSimable);

    // Clear a failed join after its feedback interval; retrying still
    // requires a fresh key press, just like the initial pursuit.
    bool joinRetryBlocked = false;
    if (g_pGame->pPlayer->Session().HasJoinFailed())
    {
        joinRetryBlocked = static_cast<LONG>(g_pGame->pPursuit->Pursuit().JoinFailureUntil() - now) > 0;
        if (!joinRetryBlocked)
        {
            g_pGame->pPlayer->Session().Reset();
            g_pGame->pPursuit->Pursuit().JoinFailureUntil() = 0;
        }
    }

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
        g_pGame->pSound->SynchronizePoliceRadioContext();
        g_pGame->pSound->StopPolicePursuitMusic();
        g_pGame->pPursuit->PursuitContinuation().Reset();
        g_pGame->pPursuit->Pursuit().PendingVehicle().Exchange(nullptr);
        g_pGame->pPursuit->Pursuit().RequestInFlightVehicle() = nullptr;
        g_pGame->pPursuit->DetachPlayerFromPursuit();
        g_pGame->pPursuit->ResetBustedAiStopState();
        g_pGame->pPursuit->Pursuit().FocusTarget() = nullptr;
        g_pGame->pPursuit->Pursuit().NextRetargetTime() = 0;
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
        m_raceState.m_pCompletedPoliceRaceEvent = nullptr;
        m_raceState.m_bVictoryFinishNotified = false;
        m_raceState.m_nBossOpponentBin = GetStatus().GetBlacklistOpponentBin();
        m_raceState.m_eBossResult = BossOperationResult::None;
        m_raceState.m_bBossResultShown = false;
        m_raceState.m_bBossExitFailureLogged = false;
        m_raceState.m_bBossBriefingPending = m_raceState.m_nBossOpponentBin != 0;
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
    if (m_raceState.m_nBossOpponentBin && (m_raceState.m_eBossResult != BossOperationResult::None || GetStatus().
                                           FindRacer(playerSimable).IsDisabled()))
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
    if (g_pGame->pSound->IsGameAudioPaused() || joinRetryBlocked || !m_race.GetRules().IsRunning() || g_pGame->pPlayer->
        Session().IsJoining() || g_pGame->pPlayer->Session().IsActive() || g_pGame->pAI->GetPursuit(
            g_pGame->pPursuit->Pursuit().NativePursuit()
        ).IsValid() || static_cast<LONG>(m_race.GetRuntime().m_dwNextPursuit - now) > 0)
    {
        return false;
    }

    PursuitTargetContext* target = g_pGame->pPursuit->pTargeting->FindPursuitTarget(
        g_pGame->pPursuit->Pursuit().FocusTarget()
    );
    const auto canRequestPursuit = [this](const PursuitTargetContext& candidate)
    {
        return g_pGame->pPursuit->pTargeting->IsSelectablePursuitTarget(candidate, true) && (
                   m_raceState.m_nBossOpponentBin || g_pGame->pPursuit->pTargeting->IsRacerVisibleToPlayer(
                       candidate.vehicle
                   ));
    };
    if (target && !canRequestPursuit(*target))
    {
        target = nullptr;
        g_pGame->pPursuit->Pursuit().FocusTarget() = nullptr;
    }
    if (!target && g_pGame->pPursuit->Pursuit().TargetCount() > 0)
    {
        float nearest = std::numeric_limits<float>::max();
        for (int index = 0; index < g_pGame->pPursuit->Pursuit().TargetCount(); ++index)
        {
            if (!canRequestPursuit(g_pGame->pPursuit->Pursuit().GetTargets()[index]))
            {
                continue;
            }
            if (g_pGame->pPursuit->Pursuit().GetTargets()[index].distanceToPlayerSquared < nearest)
            {
                nearest = g_pGame->pPursuit->Pursuit().GetTargets()[index].distanceToPlayerSquared;
                target = &g_pGame->pPursuit->Pursuit().GetTargets()[index];
            }
        }
    }
    if (!target)
    {
        return false;
    }

    g_pGame->pPursuit->Pursuit().FocusTarget() = target->simable;
    if (!keyPressed && !m_raceState.m_nBossOpponentBin)
    {
        return false;
    }
    if (!g_pGame->pPursuit->pTargeting->DispatchNativeCopToSpeedingRacer(playerVehicle, playerSimable, *target))
    {
        m_race.GetRuntime().m_dwNextPursuit = now + kRacePursuitRetryMs;
        return false;
    }
    m_race.GetRuntime().m_dwNextPursuit = now + g_pGame->pPlatform->Configuration().m_dwPursuitRequestCooldown;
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
    g_pGame->pPlatform->LogMessage(line);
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

void CRaceSystem::FinalizePoliceRace(native::ISimable* playerSimable, bool victory)
{
    // A successful arrest uses the ordinary native rival-series victory.
    // Only failures retain the police notice and return-to-patrol path.
    const bool bossOperation = m_raceState.m_nBossOpponentBin != 0 && !victory;
    if (bossOperation && !GetStatus().CanNotifyRaceAbandoned())
    {
        if (!m_raceState.m_bBossExitFailureLogged)
        {
            m_raceState.m_bBossExitFailureLogged = true;
            g_pGame->pPlatform->LogMessage("police boss operation finalization deferred: unsupported native exit");
        }
        return;
    }
    if (!g_pGame->pPlatform->pMemory->IsReadable(playerSimable) || !GetStatus().FindRacer(playerSimable).IsValid() ||
        m_race.GetRuntime().m_bResolutionInProgress || !m_race.GetRules().IsRunning() || (
            victory && !bossOperation && !g_pGame->pPlatform->Hooks().m_pNotifyRaceFinished))
    {
        return;
    }

    if (victory)
    {
        g_pGame->pPursuit->PursuitContinuation().Reset();
    }
    else
    {
        g_pGame->pPursuit->pTargeting->SuspendPoliceRacePursuit(
            EPolicePursuitTransitionReason::RaceCompleted,
            GetTickCount()
        );
    }
    g_pGame->pPlayer->Lifecycle().SetRaceActive(false);
    g_pGame->pPlayer->Lifecycle().Suspend();
    g_pGame->pSound->StopPolicePursuitMusic(true);
    if (g_pGame->pPlayer->Session().IsActive() || g_pGame->pPlayer->Session().IsJoining() || g_pGame->pAI->GetPursuit(
            g_pGame->pPursuit->Pursuit().NativePursuit()
        ).IsValid())
    {
        g_pGame->pPursuit->DetachPlayerFromPursuit();
    }
    if (!victory)
    {
        g_pGame->pSound->Radio().Clear();
    }
    g_pGame->pSound->Bullhorn().Clear();
    g_pGame->pSound->UpdatePlayerPoliceLights(g_pGame->pPlayer->PolicePlayer().GetLights().m_pVehicle, false);

    m_race.GetRuntime().m_bResolutionInProgress = true;

    // Publish arrested opponents into GRaceStatus without re-entering the
    // finish-line function with a Simable already transitioned by
    // CommitRacerBust. The latter queues an invalid asynchronous frontend
    // operation and crashes after this function returns.
    int publishedArrests = 0;
    int publishedFinishers = 0;
    const GRaceStatusView raceStatus = GetStatus();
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
    const bool playerPublished = bossOperation || (directResult && PoliceRaceResults::Publish(
                                                       raceStatus,
                                                       playerSimable,
                                                       victory
                                                   ));
    const bool raceClosed = directResult && playerPublished && raceStatus.SetActivelyRacing(false);
    if (directResult && !raceClosed)
    {
        m_race.GetRuntime().m_bResolutionInProgress = false;
        g_pGame->pPlatform->LogMessage("police result publication failed; completion deferred");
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
    if (raceStatus.GetContext() == nfs::RaceContext::Career && g_pGame->pFrontend->PoliceCareerMenu().
                                                                        HasActivePoliceCareer())
    {
        const int arrestedCount = m_race.GetRules().ArrestedCount();
        const int escapedCount = m_race.GetFinishedOpponentCount();
        campaignResult = g_pGame->pCareer->PoliceCareerProfile().RecordRaceResult(
            victory,
            static_cast<std::uint8_t>(std::min(std::max(arrestedCount, 0), kMaximumCampaignResultCount)),
            static_cast<std::uint8_t>(std::min(std::max(escapedCount, 0), kMaximumCampaignResultCount)),
            victory ? raceStatus.GetCareerCashReward() : 0u,
            static_cast<std::uint8_t>(m_raceState.m_nBossOpponentBin),
            victory && raceStatus.IsFinalBossRace()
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
            g_pGame->pPlatform->LogMessage(campaignLine);
        }
    }
    m_raceState.m_bRaceDefeatMessagePending = !victory && !bossOperation;
    m_raceState.m_bRaceDefeatMessageShown = false;
    m_raceState.m_dwRaceDefeatMessageAt = 0;
    m_raceState.m_bPostRaceResultsPending = true;
    m_race.GetRuntime().m_bResolutionInProgress = false;
    m_race.GetRules().MarkFinalized();
    const PoliceRaceResultEvent result{
        victory,
        m_race.GetRules().ArrestedCount(),
        m_race.GetFinishedOpponentCount(),
        m_race.GetRules().OpponentCount(),
        g_pGame->pCareer->PoliceCareerProfile().State().nExperience
    };
    m_listeners.NotifyListeners(
        [&result](IRaceListener& listener)
        {
            listener.OnPoliceRaceResult(result);
        }
    );

    // The frontend consumes the summary asynchronously. Preserve the
    // event-scoped finish roster until GRaceStatus leaves this world;
    // otherwise the finished racers become valid pursuit targets again
    // during the transition.
    static constexpr std::size_t kLineCapacity = 352;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "police %s objective finalized: " "player=%p nativeVictoryPending=%ld " "playerPublished=%ld raceClosed=%ld "
        "publishedArrests=%ld publishedFinishers=%ld " "arrested=%ld/%ld",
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
    g_pGame->pPlatform->LogMessage(line);
}

bool CRaceSystem::IsCurrentFinishedVehicle(const FinishedVehicle& entry) const
{
    return g_pGame->pWorld->ResolveVehicle(entry.reference).IsValid();
}

void CRaceSystem::StopFinishedVehicle(native::ISimable* simable)
{
    const auto vehicle = g_pGame->pVehicles->GetSimable(simable).GetVehicle();
    if (!vehicle.IsValid())
    {
        return;
    }
    for (auto& entry : m_finishedVehicles)
    {
        if (g_pGame->pWorld->ResolveVehicle(entry.reference).GetSimable().GetNativeObject() == simable)
        {
            return;
        }
        if (!IsCurrentFinishedVehicle(entry))
        {
            const auto reference = g_pGame->pWorld->TrackVehicle(vehicle);
            if (!reference.handle)
            {
                return;
            }
            entry = {reference, GetTickCount(), false};
            vehicle.ForceStopOn(game::vehicle_stop::ForceStop);
            return;
        }
    }
}
} // namespace cpa::runtime
