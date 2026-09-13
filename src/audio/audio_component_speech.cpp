#include "audio/audio_component.hpp"
#include "nfs/game.hpp"
#include "nfs/mw05/types.hpp"

#include "audio/constants/audio_constants.hpp"
#include "audio/police_pursuit_music.hpp"
#include "core/constants/core_constants.hpp"
#include "core/constants/numeric_constants.hpp"
#include "core/game_memory.hpp"
#include "core/vector3.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/hud_component.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/race_status.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/pursuit_component.hpp"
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

void AudioComponent::SynchronizePlayerSoundAiRegistration(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    bool registrationAllowed
)
{
    const bool shouldRegister = registrationAllowed && m_pursuitComponent.PolicePlayerDrivingSessionActive();
    const DWORD now = GetTickCount();
    native::AICopManager* manager = m_pursuitComponent.CopManager();
    native::IActivity* desiredActivity = shouldRegister
                                ? m_pursuitComponent.Player().GetSoundRegistration().ResolveActivity(manager)
                                : nullptr;
    const bool sameRejectedIdentity = shouldRegister && !m_pursuitComponent.Player().GetSoundRegistration().
                                                                            IsRegistered() && desiredActivity &&
                                      desiredActivity == m_pursuitComponent.Player().GetDiagnostics().
                                                                            m_pRejectedSoundActivity && playerVehicle ==
                                      m_pursuitComponent.Player().GetDiagnostics().m_pRejectedSoundVehicle &&
                                      playerSimable == m_pursuitComponent.Player().GetDiagnostics().
                                                                          m_pRejectedSoundSimable;
    if (sameRejectedIdentity)
    {
        return;
    }
    if (shouldRegister && !m_pursuitComponent.Player().GetSoundRegistration().IsRegistered() && static_cast<LONG>(
            m_pursuitComponent.Player().GetDiagnostics().m_dwNextSoundRegistrationAttempt - now) > 0)
    {
        return;
    }

    int rosterBefore = -1;
    m_pursuitComponent.ReadCopManagerPoliceRoster(manager, nullptr, nullptr, &rosterBefore);
    const auto update = m_pursuitComponent.Player().GetSoundRegistration().Synchronize(
        manager,
        playerVehicle,
        playerSimable,
        shouldRegister
    );
    int rosterAfter = -1;
    m_pursuitComponent.ReadCopManagerPoliceRoster(manager, nullptr, nullptr, &rosterAfter);
    LogPlayerSoundAiRegistration(update, rosterBefore, rosterAfter);

    if (update.attachSucceeded)
    {
        m_pursuitComponent.Player().GetDiagnostics().m_dwNextSoundRegistrationAttempt = 0;
        m_pursuitComponent.Player().GetDiagnostics().m_pRejectedSoundActivity = nullptr;
        m_pursuitComponent.Player().GetDiagnostics().m_pRejectedSoundVehicle = nullptr;
        m_pursuitComponent.Player().GetDiagnostics().m_pRejectedSoundSimable = nullptr;
        m_pursuitComponent.Player().GetDiagnostics().m_bSoundRegistrationFailed = false;
        m_log("PlayerCar registered as a native EAXCop radio actor " "outside AICopManager AI roster");
        return;
    }
    if (!shouldRegister)
    {
        m_pursuitComponent.Player().GetDiagnostics().m_dwNextSoundRegistrationAttempt = 0;
        m_pursuitComponent.Player().GetDiagnostics().m_pRejectedSoundActivity = nullptr;
        m_pursuitComponent.Player().GetDiagnostics().m_pRejectedSoundVehicle = nullptr;
        m_pursuitComponent.Player().GetDiagnostics().m_pRejectedSoundSimable = nullptr;
        m_pursuitComponent.Player().GetDiagnostics().m_bSoundRegistrationFailed = false;
        return;
    }
    if (update.activityUnavailable)
    {
        m_pursuitComponent.Player().GetDiagnostics().m_dwNextSoundRegistrationAttempt = now + kSoundRegistrationRetryMs;
        if (!m_pursuitComponent.Player().GetDiagnostics().m_bSoundRegistrationFailed)
        {
            m_log("SoundAI activity unavailable or vtable mismatch; " "player voice-unit registration will retry");
            m_pursuitComponent.Player().GetDiagnostics().m_bSoundRegistrationFailed = true;
        }
    }
    else if (update.attachAttempted && !update.attachSucceeded)
    {
        m_pursuitComponent.Player().GetDiagnostics().m_dwNextSoundRegistrationAttempt = 0;
        m_pursuitComponent.Player().GetDiagnostics().m_pRejectedSoundActivity = update.activity;
        m_pursuitComponent.Player().GetDiagnostics().m_pRejectedSoundVehicle = playerVehicle;
        m_pursuitComponent.Player().GetDiagnostics().m_pRejectedSoundSimable = playerSimable;
        if (!m_pursuitComponent.Player().GetDiagnostics().m_bSoundRegistrationFailed)
        {
            m_log(
                update.activityAttachSucceeded
                    ? "SoundAI failed to create PlayerCar EAXCop actor; "
                    "retry suppressed until the activity or PlayerCar " "identity changes"
                    : "SoundAI rejected PlayerCar Attach; retry suppressed "
                    "until the activity or PlayerCar identity changes"
            );
            m_pursuitComponent.Player().GetDiagnostics().m_bSoundRegistrationFailed = true;
        }
    }
}

void AudioComponent::SynchronizePoliceRadioContext()
{
    native::IActivity* soundActivity = m_pursuitComponent.Player().GetSoundRegistration().Activity();
    void* voiceActor = m_pursuitComponent.Player().GetSoundRegistration().VoiceActor();
    native::IPursuit* pursuit = IPursuitView(m_pursuitComponent.Pursuit().NativePursuit()).IsValid()
                        ? m_pursuitComponent.Pursuit().NativePursuit()
                        : nullptr;
    const bool active = m_pursuitComponent.PlayerPursuitPresentationActive();
    const bool playerHasSight = active && PlayerHasPursuitSight(pursuit);
    const bool cooldown = active && pursuit && IPursuitView(pursuit).IsInCooldown() && !playerHasSight;
    const bool offenderBusted = pursuit && (IPursuitView(pursuit).IsPerpBusted() || IPursuitView(pursuit).
                                            GetPursuitStatus() == PursuitStatus::Busted);
    SynchronizePlayerSpeechContext(g_pGame->pAI->pSoundAI->ResolvePrimary(soundActivity));
    if (offenderBusted)
    {
        const auto* target = m_targetingComponent.FindPursuitTarget(IPursuitView(pursuit).GetTargetSimable());
        void* soundAi = g_pGame->pAI->pSoundAI->ResolvePrimary(soundActivity);
        if (soundAi && target && target->lastPursuitHeat >= 1.0f)
        {
            game::Field<int>(soundAi, game::layout::SoundAiHeat) = static_cast<int>(target->lastPursuitHeat);
        }
    }
    const auto update = m_pursuitComponent.Pursuit().GetRadio().Synchronize(
        soundActivity,
        voiceActor,
        pursuit,
        active,
        cooldown,
        offenderBusted,
        GetTickCount()
    );

    // SoundAI::UpdateStateMachines calls SyncPursuit only when one of its
    // existing pursuit pointers fails a native predicate. With multiple
    // AI racers, both pointers can remain valid while naming a different
    // pursuit, so the conditional callsite hook never gets another chance
    // to promote PlayerCar's selected target. Maintain the two native
    // slots here every gameplay frame, immediately before MusicFlow reads
    // them below.
    void* soundAi = g_pGame->pAI->pSoundAI->ResolvePrimary(soundActivity);
    const auto promotion = m_pursuitComponent.Pursuit().GetRadio().PromoteAfterNativeSync(soundAi);
    // The new pursuit must own both native slots before publishing offender
    // Heat/sight. The next start-report tick then sees this pursuit's data.
    SynchronizePlayerSpeechContext(soundAi);
    const DWORD reportNow = GetTickCount();
    if (!active)
    {
        State().m_pLocationPursuit = nullptr;
        State().m_dwNextLocationReport = 0;
    }
    else if (State().m_pLocationPursuit != pursuit)
    {
        State().m_pLocationPursuit = pursuit;
        State().m_dwNextLocationReport = reportNow + 15000u;
    }
    else if (
    playerHasSight && !cooldown && !offenderBusted &&
    static_cast<LONG>(reportNow - State().m_dwNextLocationReport) >= 0)
    {
        const bool invoked = g_pGame->pAI->pSoundAI->DispatchLocationReport(soundActivity, voiceActor, pursuit);
        State().m_dwNextLocationReport = reportNow + (invoked ? 20000u : 1000u);
        if (invoked)
        {
            m_log("PlayerCar native location/direction report requested for selected offender");
        }
    }
    if (promotion.promoted)
    {
        m_pursuitComponent.Pursuit().GetDiagnostics().m_pRadioPromotionFailure = nullptr;
        if (m_pursuitComponent.Pursuit().GetDiagnostics().m_pRadioPromotedPursuit != promotion.selectedPursuit)
        {
            static constexpr std::size_t kLineCapacity = 288;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "PlayerCar visual pursuit bound to SoundAI: " "sound=%p pursuit=%p previous=%p nativeAI=%p "
                "reboundAI=%ld normalized=%ld",
                promotion.soundAi,
                promotion.selectedPursuit,
                promotion.previousPursuit,
                promotion.nativeAiPursuit,
                promotion.reboundNativeAiPursuit ? 1 : 0,
                promotion.normalizedConversationState ? 1 : 0
            );
            m_log(line);
            m_pursuitComponent.Pursuit().GetDiagnostics().m_pRadioPromotedPursuit = promotion.selectedPursuit;
        }
    }

    if ((update.targetReacquired || update.targetSwitchReacquired) && promotion.promoted)
    {
        const auto visual = g_pGame->pAI->pSoundAI->DispatchRegainVisual(soundActivity, voiceActor, pursuit);
        static constexpr std::size_t kLineCapacity = 512;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "PlayerCar native RegainVisual: pursuit=%p actor=%p " "invoked=%ld context=%ld focus=%ld actors=%ld "
            "reason=%s",
            pursuit,
            visual.actor,
            visual.invoked ? 1 : 0,
            visual.pursuitContextMatched ? 1 : 0,
            visual.focus,
            visual.voiceActorCount,
            update.targetSwitchReacquired ? "target-switch" : "cooldown-recovery"
        );
        m_log(line);
    }

    if (update.outcomeHoldStarted)
    {
        static constexpr std::size_t kLineCapacity = 176;
        char line[kLineCapacity]{};
        wsprintfA(line, "police radio retaining busted pursuit outcome: " "pursuit=%p", pursuit);
        m_log(line);
    }
    if (update.bustedOutcome.dispatched)
    {
        static constexpr std::size_t kLineCapacity = 256;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native PlayerCar arrest radio event requested: " "pursuit=%p previousState=%ld previousFocus=%ld "
            "actors=%ld",
            pursuit,
            update.bustedOutcome.previousState,
            update.bustedOutcome.previousFocus,
            update.bustedOutcome.voiceActorCount
        );
        m_log(line);
    }
    if (update.roadblock.invoked)
    {
        static constexpr std::size_t kLineCapacity = 224;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native RoadblockFlow radio update invoked: " "pursuit=%p flow=%p flags=%08lX->%08lX",
            pursuit,
            update.roadblock.flow,
            update.roadblock.flagsBefore,
            update.roadblock.flagsAfter
        );
        m_log(line);
    }
    if (update.startContext.prepared)
    {
        static constexpr std::size_t kLineCapacity = 224;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native police radio start context prepared: " "focus=%ld->%ld flags=%08lX->%08lX",
            update.startContext.previousFocus,
            update.startContext.focus,
            update.startContext.previousFlags,
            update.startContext.flags
        );
        m_log(line);
    }
    if (update.startReport.dispatched)
    {
        static constexpr std::size_t kLineCapacity = 320;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native PlayerCar pursuit-start radio report " "dispatched: pursuit=%p actor=%p state=%ld->%ld "
            "pursuitState=%ld focus=%ld actors=%ld leader=%ld " "setup=%p stage=%ld->%ld dispatch=%p",
            pursuit,
            update.startReport.actor,
            update.startReport.actorStateBefore,
            update.startReport.actorStateAfter,
            update.startReport.pursuitState,
            update.startReport.focus,
            update.startReport.voiceActorCount,
            update.startReport.leaderAccepted ? 1 : 0,
            update.startReport.setupFlow,
            update.startReport.setupStageBefore,
            update.startReport.setupStageAfter,
            update.startReport.dispatcher
        );
        m_log(line);
    }
    else if (update.startReport.actor && update.startReport.leaderAttempted)
    {
        static constexpr std::size_t kLineCapacity = 288;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native PlayerCar pursuit-start radio report " "rejected: pursuit=%p actor=%p state=%ld->%ld "
            "pursuitState=%ld actors=%ld leader=%ld/%ld " "setup=%p stage=%ld->%ld dispatch=%p/%ld",
            pursuit,
            update.startReport.actor,
            update.startReport.actorStateBefore,
            update.startReport.actorStateAfter,
            update.startReport.pursuitState,
            update.startReport.voiceActorCount,
            update.startReport.leaderAttempted ? 1 : 0,
            update.startReport.leaderAccepted ? 1 : 0,
            update.startReport.setupFlow,
            update.startReport.setupStageBefore,
            update.startReport.setupStageAfter,
            update.startReport.dispatcher,
            update.startReport.dispatcherAvailable ? 1 : 0
        );
        m_log(line);
    }
    if (update.outcomeHoldFinished)
    {
        m_log(
            update.outcomeWasDispatched
                ? "police radio busted outcome playback completed; " "terminal state remains latched"
                : "police radio busted outcome unavailable; " "no native voice actor accepted the report"
        );
    }
    if (update.outcomeStateReleased)
    {
        m_log("police radio released busted outcome after SoundAI " "detached the completed pursuit");
    }
    if (update.cooldownRecovery.restored)
    {
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "police radio target reacquired: " "pursuit=%p focus=%ld->%ld",
            pursuit,
            update.cooldownRecovery.previousFocus,
            update.cooldownRecovery.focus
        );
        m_log(line);
    }
    if (update.targetSwitchCompleted)
    {
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
        wsprintfA(line, "police radio context retargeted without " "ending operation: pursuit=%p", pursuit);
        m_log(line);
    }
    if (update.targetSwitchExpired)
    {
        m_log("police radio target-switch hand-off expired");
    }

    if (!m_pursuitComponent.Pursuit().GetRadio().IsActive())
    {
        m_pursuitComponent.Pursuit().GetDiagnostics().m_pRadioPromotedPursuit = nullptr;
        m_pursuitComponent.Pursuit().GetDiagnostics().m_pRadioPromotionFailure = nullptr;
    }
}

void AudioComponent::StopPolicePursuitMusic(bool preserveContinuation)
{
    if (preserveContinuation && m_pursuitComponent.PursuitContinuation().IsPending())
    {
        // The race-scoped pursuit is being replaced, not completed.
        // Keep the score lease until Free Roam confirms or cancels it.
        return;
    }
    const auto update = m_pursuitComponent.Pursuit().GetMusic().Stop();
    const auto nativeUpdate = g_pGame->pMusic->Synchronize(
        m_pursuitComponent.Player().GetSoundRegistration().Activity(),
        update
    );
    if (update.m_bRelease)
    {
        static constexpr std::size_t kLineCapacity = 288;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native police pursuit music released: " "pursuit=%p sound=%p state=%ld->%ld native=%ld "
            "music=%p mode=%ld->%ld stopped=%ld",
            update.m_pPursuit,
            nativeUpdate.m_pSoundAi,
            nativeUpdate.m_nPreviousState,
            nativeUpdate.m_nState,
            nativeUpdate.m_bReleased ? 1 : 0,
            nativeUpdate.m_pMusicFlow,
            nativeUpdate.m_nPreviousMusicMode,
            nativeUpdate.m_nMusicMode,
            nativeUpdate.m_bMusicStopped ? 1 : 0
        );
        m_log(line);
    }
}

void AudioComponent::SynchronizePolicePursuitMusic(native::IVehicle* playerVehicle, bool policeArrestRace)
{
    if (m_pursuitComponent.PursuitContinuation().IsPending())
    {
        // Do not publish the outgoing world's pursuit pointers or release
        // its music while the continuation resolves and rejoins the target.
        return;
    }
    const bool pursuitActive = m_pursuitComponent.PlayerPursuitPresentationActive();
    native::IPursuit* pursuit = pursuitActive && IPursuitView(m_pursuitComponent.Pursuit().GetSession().activePursuit).IsValid()
                        ? m_pursuitComponent.Pursuit().GetSession().activePursuit
                        : nullptr;
    native::ISimable* target = pursuit ? m_pursuitComponent.Pursuit().GetSession().activeTarget : nullptr;

    SPolicePursuitMusicContext context{};
    context.m_pOperation = policeArrestRace ? m_raceComponent.RaceParameters() : playerVehicle;
    context.m_pPursuit = pursuit;
    context.m_pTarget = target;
    context.m_bRuntimeActive = m_pursuitComponent.PoliceRuntimeHooksActive();
    context.m_bPursuitConfirmed = pursuitActive;
    context.m_bJoinPending = m_pursuitComponent.Pursuit().GetSession().IsJoining();
    context.m_bKeepBetweenTargets = policeArrestRace || m_pursuitComponent.Pursuit().GetTargetSelector().IsInProgress();
    context.m_bRaceOperation = policeArrestRace;
    // Ordinary races still classify PlayerCar as a racer. Their exit can
    // replace the score even when the police-only race rules are disabled.
    context.m_bRaceWorld = !g_pGame->GetRaceStatus().IsFreeroam();
    if (pursuit && target)
    {
        const IPursuitView nativePursuit(pursuit);
        PursuitTargetContext* targetContext = m_targetingComponent.FindPursuitTarget(target);
        // Consume the same per-frame observation exposed by the player's
        // IPursuitAI bridge.  Recomputing against the periodically cached
        // target context here made radio, music and pursuit AI disagree.
        const bool playerHasSight = PlayerHasPursuitSight(pursuit);
        const IVehicleView policeVehicle(playerVehicle);
        const IVehicleView targetVehicle(
            targetContext ? targetContext->vehicle : ISimableView(target).GetVehicle().GetNativeObject()
        );
        const Vector3* policePosition = policeVehicle.GetPosition();
        const Vector3* targetPosition = targetVehicle.GetPosition();
        context.m_fDistanceToTargetSquared = policePosition && targetPosition
                                                 ? DistanceSquared(
                                                     *policePosition,
                                                     *targetPosition
                                                 )
                                                 : targetContext
                                                 ? targetContext->distanceToPlayerSquared
                                                 : 0.0f;
        context.m_fArrestProgress = nativePursuit.GetArrestProgress();
        context.m_fPoliceSpeed = policeVehicle.GetAbsoluteSpeed();
        context.m_fTargetSpeed = targetVehicle.GetAbsoluteSpeed();
        context.m_bTargetInSight = playerHasSight;
        context.m_bPursuitInCooldown = nativePursuit.IsInCooldown() && !playerHasSight;
        context.m_bTargetBusted = nativePursuit.IsPerpBusted();
    }

    const auto update = m_pursuitComponent.Pursuit().GetMusic().Synchronize(context);
    const auto nativeUpdate = g_pGame->pMusic->Synchronize(
        m_pursuitComponent.Player().GetSoundRegistration().Activity(),
        update
    );

    if (((update.m_bAcquire || update.m_bRebind || update.m_bReacquired) && nativeUpdate.m_bPublished) || (
            nativeUpdate.m_bMusicStartAttempted && nativeUpdate.m_bMusicStarted) || nativeUpdate.m_bRaceMusicRestored)
    {
        static constexpr std::size_t kLineCapacity = 576;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native police pursuit music %s: " "pursuit=%p target=%p sound=%p state=%ld->%ld "
            "focus=%ld->%ld restored=%ld " "music=%p mode=%ld->%ld start=%ld/%ld "
            "slot=%ld audible=%ld raceFallback=%ld " "raceRestored=%ld event=%08lX/%08lX gate=%ld/%ld "
            "control=%ld/%ld native=%ld->%ld override=%ld",
            update.m_bAcquire ? "acquired" : update.m_bRebind ? "retargeted" : "reacquired",
            update.m_pPursuit,
            update.m_pTarget,
            nativeUpdate.m_pSoundAi,
            nativeUpdate.m_nPreviousState,
            nativeUpdate.m_nState,
            nativeUpdate.m_nPreviousFocus,
            nativeUpdate.m_nFocus,
            nativeUpdate.m_bPursuitContextRestored ? 1 : 0,
            nativeUpdate.m_pMusicFlow,
            nativeUpdate.m_nPreviousMusicMode,
            nativeUpdate.m_nMusicMode,
            nativeUpdate.m_bMusicStartAttempted ? 1 : 0,
            nativeUpdate.m_bMusicStarted ? 1 : 0,
            nativeUpdate.m_nMusicSlotState,
            nativeUpdate.m_bMusicAudible ? 1 : 0,
            nativeUpdate.m_bRaceMusicFallback ? 1 : 0,
            nativeUpdate.m_bRaceMusicRestored ? 1 : 0,
            nativeUpdate.m_nCurrentMusicEvent,
            nativeUpdate.m_nRestoredRaceEvent,
            nativeUpdate.m_bAudioGateAcquired ? 1 : 0,
            nativeUpdate.m_bAudioGateHeld ? 1 : 0,
            nativeUpdate.m_nControl,
            nativeUpdate.m_bControlPublished ? 1 : 0,
            nativeUpdate.m_nPreviousControl,
            nativeUpdate.m_nAppliedControl,
            nativeUpdate.m_bControlWasOverridden ? 1 : 0
        );
        m_log(line);
    }
}

void AudioComponent::SynchronizePoliceBullhorn(native::IVehicle* playerVehicle, DWORD now)
{
    native::IPursuit* pursuit = IPursuitView(m_pursuitComponent.Pursuit().GetSession().activePursuit).IsValid()
                        ? m_pursuitComponent.Pursuit().GetSession().activePursuit
                        : nullptr;
    const bool pursuitActive =
    m_config.m_bBullhornEnabled && m_pursuitComponent.PlayerPursuitPresentationActive() && pursuit;

    native::IVehicle* targetVehicle = nullptr;
    float distanceSquared = 0.0f;
    bool commandEligible = false;
    auto* activeTarget = pursuitActive
                             ? m_targetingComponent.FindPursuitTarget(
                                 m_pursuitComponent.Pursuit().GetSession().activeTarget
                             )
                             : nullptr;
    if (
    activeTarget && !IPursuitView(pursuit).IsInCooldown() &&
    m_targetingComponent.IsRacerDetected(playerVehicle, *activeTarget))
    {
        targetVehicle = activeTarget->vehicle;
        const Vector3* playerPosition = IVehicleView(playerVehicle).GetPosition();
        const Vector3* targetPosition = IVehicleView(targetVehicle).GetPosition();
        if (targetVehicle && IVehicleView(targetVehicle).IsActive() && !IVehicleView(targetVehicle).IsDestroyed() &&
            playerPosition && targetPosition)
        {
            distanceSquared = DistanceSquared(*playerPosition, *targetPosition);
            commandEligible = distanceSquared <= m_config.m_fBullhornRange * m_config.m_fBullhornRange;
        }
    }

    const auto update = m_pursuitComponent.Pursuit().GetBullhorn().Synchronize(
        m_pursuitComponent.Player().GetSoundRegistration().Activity(),
        m_pursuitComponent.Player().GetSoundRegistration().VoiceActor(),
        pursuit,
        pursuitActive,
        commandEligible,
        now
    );
    if (update.pursuitChanged)
    {
        m_pursuitComponent.Pursuit().GetDiagnostics().m_pBullhornFailure = nullptr;
    }
    if (update.speech.invoked)
    {
        const int distanceMeters = static_cast<int>(std::sqrt(distanceSquared) + numeric::PositiveIntegerRoundingBias);
        const int targetSpeedKph = targetVehicle
                                       ? static_cast<int>(
                                           IVehicleView(targetVehicle).GetAbsoluteSpeed() *
                                           kKilometersPerHourPerMeterPerSecond + numeric::PositiveIntegerRoundingBias)
                                       : 0;
        static constexpr std::size_t kLineCapacity = 288;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native PlayerCar bullhorn command requested: " "pursuit=%p actor=%p target=%p distance=%ldm "
            "targetSpeed=%ldkph actorState=%ld actors=%ld " "bullhorn=%ld",
            pursuit,
            update.speech.actor,
            m_pursuitComponent.Pursuit().GetSession().activeTarget,
            distanceMeters,
            targetSpeedKph,
            update.speech.actorState,
            update.speech.voiceActorCount,
            update.speech.setupInvoked ? 1 : 0
        );
        m_log(line);
        m_pursuitComponent.Pursuit().GetDiagnostics().m_pBullhornFailure = nullptr;
    }
    else if (update.retryScheduled && m_pursuitComponent.Pursuit().GetDiagnostics().m_pBullhornFailure != pursuit)
    {
        static constexpr std::size_t kLineCapacity = 320;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "PlayerCar bullhorn voice unavailable; retry scheduled: " "pursuit=%p actor=%p attempted=%ld actors=%ld "
            "context=%ld leader=%ld/%ld",
            pursuit,
            update.speech.actor,
            update.speech.attempted ? 1 : 0,
            update.speech.voiceActorCount,
            update.speech.pursuitContextMatched ? 1 : 0,
            update.speech.leaderAttempted ? 1 : 0,
            update.speech.leaderAccepted ? 1 : 0
        );
        m_log(line);
        m_pursuitComponent.Pursuit().GetDiagnostics().m_pBullhornFailure = pursuit;
    }
    if (!pursuitActive)
    {
        m_pursuitComponent.Pursuit().GetDiagnostics().m_pBullhornFailure = nullptr;
    }
}

void AudioComponent::SynchronizeSuspectObservations(DWORD now)
{
    native::IPursuit* pursuit = IPursuitView(m_pursuitComponent.Pursuit().GetSession().activePursuit).IsValid()
                        ? m_pursuitComponent.Pursuit().GetSession().activePursuit
                        : nullptr;
    const bool pursuitActive = m_pursuitComponent.PlayerPursuitPresentationActive() && pursuit &&
                               !IPursuitView(pursuit).IsInCooldown() && !IPursuitView(pursuit).IsPerpBusted() &&
                               m_pursuitComponent.Pursuit().GetRadio().AllowsObservationSpeech(now);
    auto* target = pursuitActive
                       ? m_targetingComponent.FindPursuitTarget(m_pursuitComponent.Pursuit().GetSession().activeTarget)
                       : nullptr;

    const auto update = m_pursuitComponent.Pursuit().GetSuspectObservations().Synchronize(
        m_pursuitComponent.Player().GetSoundRegistration().Activity(),
        m_pursuitComponent.Player().GetSoundRegistration().VoiceActor(),
        pursuit,
        target ? target->vehicle : nullptr,
        pursuitActive,
        now
    );
    if (!update.m_bManeuverDetected)
    {
        return;
    }

    const char* maneuver = "BEHAVIOUR";
    switch (update.m_maneuver)
    {
    case nfs::EPoliceSuspectManeuver::Brake:
        maneuver = "BRAKE";
        break;
    case nfs::EPoliceSuspectManeuver::UTurn:
        maneuver = "U-TURN";
        break;
    case nfs::EPoliceSuspectManeuver::Behaviour:
        break;
    }

    static constexpr std::size_t kLineCapacity = 320;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "suspect maneuver %s: pursuit=%p target=%p " "speed=%ldkph decel=%ld/10mps2 headingDot=%ld/1000 "
        "voice=%ld context=%ld focus=%ld actors=%ld",
        maneuver,
        pursuit,
        target ? target->simable : nullptr,
        static_cast<int>(update.m_fSpeedMetersPerSecond * kKilometersPerHourPerMeterPerSecond +
                         numeric::PositiveIntegerRoundingBias),
        static_cast<int>(update.m_fDeceleration * kDiagnosticDecelerationScale),
        static_cast<int>(update.m_fHeadingDot * kDiagnosticFractionScale),
        update.m_speech.invoked ? 1 : 0,
        update.m_speech.pursuitContextMatched ? 1 : 0,
        update.m_speech.focus,
        update.m_speech.voiceActorCount
    );
    m_log(line);
}

void AudioComponent::OnSoundAiSyncPursuit(void* soundAi)
{
    if (!m_hooks.m_pSoundAiSyncPursuit)
    {
        return;
    }
    if (!m_pursuitComponent.PoliceRuntimeHooksActive())
    {
        // GRaceStatus enters loading before PlayerCar and mPlayMode are
        // replaced. Do not restore the promoted pursuit after native
        // SoundAI has begun detaching the outgoing world.
        m_pursuitComponent.Pursuit().GetRadio().Clear();
        m_pursuitComponent.Pursuit().GetDiagnostics().m_pRadioPromotedPursuit = nullptr;
        m_pursuitComponent.Pursuit().GetDiagnostics().m_pRadioPromotionFailure = nullptr;
        m_hooks.m_pSoundAiSyncPursuit(soundAi);
        return;
    }
    m_pursuitComponent.Pursuit().GetRadio().RestoreOutcomeVoiceContext(soundAi, nullptr);
    m_hooks.m_pSoundAiSyncPursuit(soundAi);
    m_pursuitComponent.Pursuit().GetRadio().RestoreOutcomeVoiceContext(soundAi, nullptr);

    const auto promotion = m_pursuitComponent.Pursuit().GetRadio().PromoteAfterNativeSync(soundAi);
    if (promotion.promoted)
    {
        m_pursuitComponent.Pursuit().GetDiagnostics().m_pRadioPromotionFailure = nullptr;
        if (m_pursuitComponent.Pursuit().GetDiagnostics().m_pRadioPromotedPursuit != promotion.selectedPursuit)
        {
            static constexpr std::size_t kLineCapacity = 320;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "native police radio pursuit activated: " "sound=%p pursuit=%p nativeAI=%p previous=%p "
                "state=%ld focus=%ld actors=%ld " "attached=%ld/%ld reboundAI=%ld normalized=%ld",
                promotion.soundAi,
                promotion.selectedPursuit,
                promotion.nativeAiPursuit,
                promotion.previousPursuit,
                promotion.previousState,
                promotion.focus,
                promotion.voiceActorCount,
                promotion.selectedPursuitAlreadyAttached ? 1 : 0,
                promotion.attachedSelectedPursuit ? 1 : 0,
                promotion.reboundNativeAiPursuit ? 1 : 0,
                promotion.normalizedConversationState ? 1 : 0
            );
            m_log(line);
            m_pursuitComponent.Pursuit().GetDiagnostics().m_pRadioPromotedPursuit = promotion.selectedPursuit;
        }
        return;
    }

    if (promotion.attempted && m_pursuitComponent.Pursuit().GetDiagnostics().m_pRadioPromotionFailure != promotion.
        selectedPursuit)
    {
        static constexpr std::size_t kLineCapacity = 256;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native police radio pursuit activation failed: " "sound=%p selected=%p nativeAI=%p state=%ld "
            "actors=%ld",
            promotion.soundAi,
            promotion.selectedPursuit,
            promotion.nativeAiPursuit,
            promotion.previousState,
            promotion.voiceActorCount
        );
        m_log(line);
        m_pursuitComponent.Pursuit().GetDiagnostics().m_pRadioPromotionFailure = promotion.selectedPursuit;
    }
}

void AudioComponent::OnSoundAiUpdateVoiceActors(void* soundAi)
{
    if (!m_hooks.m_pSoundAiUpdateVoiceActors)
    {
        return;
    }
    // Native actor updates may report a lost suspect as soon as the target
    // disappears. Publish a retained arrest before that pass, not only after.
    m_pursuitComponent.Pursuit().GetRadio().RestoreOutcomeVoiceContext(soundAi, nullptr);
    m_hooks.m_pSoundAiUpdateVoiceActors(soundAi);
    // LocalPlayer telemetry and the AI-only actor pass have now finished.
    // Publish the selected offender before the native speech scheduler.
    if (g_pGame->pAI->pSoundAI->ResolvePrimary(m_pursuitComponent.Player().GetSoundRegistration().Activity()) == soundAi)
    {
        SynchronizePlayerSpeechContext(soundAi);
        m_pursuitComponent.Pursuit().GetRadio().RestoreOutcomeVoiceContext(
        soundAi, m_pursuitComponent.Player().GetSoundRegistration().VoiceActor()
        );
        // Queue the outcome after native terminal cleanup and actor refresh,
        // immediately before SoundAI runs its speech scheduler.
        const auto outcome = m_pursuitComponent.Pursuit().GetRadio().DispatchPendingOutcome(
        m_pursuitComponent.Player().GetSoundRegistration().Activity(),
        m_pursuitComponent.Player().GetSoundRegistration().VoiceActor(),
        GetTickCount()
        );
        if (outcome.dispatched)
        {
            m_log("PlayerCar arrest report accepted by native speech queue after actor update");
        }
    }
}

void AudioComponent::OnSoundAiUpdatePoliceVehicles(void* soundAi)
{
    if (!m_hooks.m_pSoundAiUpdatePoliceVehicles)
    {
        return;
    }

    // Preserve the complete native observation pass first. PlayerCar is
    // then folded into the same minimum-distance value as an additional
    // police unit; every other AI-cop contribution remains untouched.
    m_hooks.m_pSoundAiUpdatePoliceVehicles(soundAi);
    if (!m_pursuitComponent.PoliceRuntimeHooksActive() || !m_pursuitComponent.PlayerPursuitPresentationActive() || !
        GameMemory::IsReadable(soundAi, game::layout::SoundAiCopObservationCount + sizeof(std::uint16_t)))
    {
        return;
    }

    native::IPursuit* pursuit = m_pursuitComponent.Pursuit().GetSession().activePursuit;
    const void* soundPursuit = game::Field<void*>(soundAi, game::layout::SoundAiPursuit);
    const void* soundAiPursuit = game::Field<void*>(soundAi, game::layout::SoundAiAiPursuit);
    if ((pursuit != soundPursuit && pursuit != soundAiPursuit) || !IPursuitView(pursuit).IsValid())
    {
        return;
    }

    const IVehicleView playerVehicle(m_pursuitComponent.Player().GetVehicle());
    const IVehicleView targetVehicle = ISimableView(IPursuitView(pursuit).GetTargetSimable()).GetVehicle();
    const Vector3* playerPosition = playerVehicle.GetPosition();
    const Vector3* targetPosition = targetVehicle.GetPosition();
    if (!playerPosition || !targetPosition)
    {
        return;
    }

    const float playerDistance = std::sqrt(DistanceSquared(*playerPosition, *targetPosition));
    if (!std::isfinite(playerDistance))
    {
        return;
    }

    float& nearestPoliceDistance = game::Field<float>(soundAi, game::layout::SoundAiNearestCopDistance);
    if (!std::isfinite(nearestPoliceDistance) || nearestPoliceDistance < 0.0f || playerDistance < nearestPoliceDistance)
    {
        nearestPoliceDistance = playerDistance;
    }

    // +0x148 is zero-extended from the native scan's accepted-observation
    // byte at 0x721412. A PlayerCar has no AICopCar observation task, so
    // contribute its positive sight result explicitly and only once.
    if (PlayerHasPursuitSight(pursuit))
    {
        auto& observationCount = game::Field<std::uint16_t>(soundAi, game::layout::SoundAiCopObservationCount);
        if (observationCount < UINT8_MAX)
        {
            ++observationCount;
        }
    }
}

void AudioComponent::OnMusicFlowSetControl(void* musicFlow, const void* message)
{
    if (!m_hooks.m_pMusicFlowSetControl)
    {
        return;
    }
    std::uint8_t overridden[game::layout::MusicControlMessageSize]{};
    const void* effectiveMessage = message;
    if (g_pGame->pMusic->OverridePursuitControl(musicFlow, message, overridden, sizeof(overridden)))
    {
        effectiveMessage = overridden;
    }
    m_hooks.m_pMusicFlowSetControl(musicFlow, effectiveMessage);
}

void AudioComponent::OnMusicFlowStopInteractive(void* musicFlow)
{
    if (!m_hooks.m_pMusicFlowStopInteractive)
    {
        return;
    }
    if (g_pGame->pMusic->ShouldHoldInteractiveScore(musicFlow))
    {
        m_log("blocked native MusicFlow pursuit-score stop during active police pursuit");
        return;
    }
    m_hooks.m_pMusicFlowStopInteractive(musicFlow);
}

void AudioComponent::OnMusicFlowStartLicensed(void* musicFlow, std::uint32_t eventId)
{
    if (!m_hooks.m_pMusicFlowStartLicensed)
    {
        return;
    }
    if (g_pGame->pMusic->ShouldHoldInteractiveScore(musicFlow))
    {
        static constexpr std::size_t kLineCapacity = 176;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "blocked licensed MusicFlow takeover during active police pursuit: event=%08lX",
            static_cast<DWORD>(eventId)
        );
        m_log(line);
        return;
    }
    m_hooks.m_pMusicFlowStartLicensed(musicFlow, eventId);
}

void AudioComponent::OnEaxCopLostVisual(void* eaxCop)
{
    if (!m_hooks.m_pEaxCopLostVisual)
    {
        return;
    }
    const DWORD now = GetTickCount();
    const bool explicitHold = m_audioState.m_dwSuppressLostVisualUntil != 0 && static_cast<LONG>(
                                  m_audioState.m_dwSuppressLostVisualUntil - now) > 0;
    native::IPursuit* pursuit = m_pursuitComponent.Pursuit().NativePursuit();
    const bool busted = IPursuitView(pursuit).IsValid() && (
                            IPursuitView(pursuit).IsPerpBusted() || IPursuitView(pursuit).GetPursuitStatus() ==
                            PursuitStatus::Busted);
    const bool positivePlayerObservation = m_pursuitComponent.PlayerPursuitPresentationActive() && IPursuitView(pursuit)
                                           .IsValid() && !IPursuitView(pursuit).IsPerpBusted() && (
                                               m_pursuitComponent.Player().GetPursuitAI().canSeeTarget || IPursuitView(
                                                   pursuit
                                               ).IsPerpInSight());
    if (m_pursuitComponent.PoliceRuntimeHooksActive() && (
            busted || explicitHold || positivePlayerObservation || m_pursuitComponent.Pursuit().GetTargetSelector().
            IsInProgress() || m_pursuitComponent.Pursuit().GetRadio().ShouldSuppressLostVisual(now)))
    {
        m_log(
            positivePlayerObservation
                ? "suppressed contradictory EAXCop LostVisual while player has direct pursuit sight"
                : "suppressed contradictory EAXCop LostVisual during arrest/target hand-off"
        );
        return;
    }
    m_hooks.m_pEaxCopLostVisual(eaxCop);
}

void AudioComponent::LogPlayerSoundAiRegistration(
    const SoundAiRegistrationUpdate& update,
    int rosterBefore,
    int rosterAfter
)
{
    if (update.detachAttempted)
    {
        static constexpr std::size_t kLineCapacity = 288;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "SoundAI player unit detach: sound=%p vehicle=%p " "activity=%ld voice=%ld roster=%ld->%ld",
            update.previousActivity,
            update.previousVehicle,
            update.detachSucceeded ? 1 : 0,
            update.voiceActorRemoveAttempted ? (update.voiceActorRemoveSucceeded ? 1 : 0) : -1,
            rosterBefore,
            rosterAfter
        );
        m_log(line);
    }
    else if (update.staleRegistrationForgotten)
    {
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "stale SoundAI player unit forgotten safely: " "sound=%p vehicle=%p",
            update.previousActivity,
            update.previousVehicle
        );
        m_log(line);
    }

    if (update.attachAttempted)
    {
        static constexpr std::size_t kLineCapacity = 320;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "SoundAI player unit attach: sound=%p vehicle=%p " "activity=%ld voice=%ld actors=%ld->%ld "
            "unitId=%lu actor=%p " "roster=%ld->%ld",
            update.activity,
            update.vehicle,
            update.activityAttachSucceeded ? 1 : 0,
            update.voiceActorAddSucceeded ? 1 : 0,
            update.voiceActorsBefore,
            update.voiceActorsAfter,
            update.voiceActorId,
            update.voiceActor,
            rosterBefore,
            rosterAfter
        );
        m_log(line);
        if (update.activityAlreadyAttached)
        {
            m_log("SoundAI voice actor reused PlayerCar native " "IAttachable graph edge");
        }
    }

    if (rosterBefore >= 0 && rosterAfter >= 0 && rosterBefore != rosterAfter)
    {
        static constexpr std::size_t kLineCapacity = 176;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "ERROR: SoundAI-only registration changed police " "AI roster: %ld->%ld",
            rosterBefore,
            rosterAfter
        );
        m_log(line);
    }
}

bool AudioComponent::PlayerHasPursuitSight(native::IPursuit* pursuit)
{
    if (!IPursuitView(pursuit).IsValid())
    {
        return false;
    }
    const IPursuitView nativePursuit(pursuit);
    // The stock pursuit board already consumes these two native fields.
    // Use the same observation for radio and music, while retaining the
    // close-range/FOV bridge as an early positive signal between native
    // pursuit updates.
    return m_pursuitComponent.Player().GetPursuitAI().canSeeTarget || nativePursuit.IsPerpInSight();
}

void AudioComponent::SynchronizePlayerSpeechContext(void* soundAi)
{
    if (!m_pursuitComponent.PoliceRuntimeHooksActive() || !m_pursuitComponent.Pursuit().GetRadio().IsActive() || !
        soundAi || g_pGame->pAI->pSoundAI->ResolvePrimary(m_pursuitComponent.Player().GetSoundRegistration().Activity()) != soundAi)
    {
        return;
    }
    native::IPursuit* pursuit = m_pursuitComponent.Pursuit().GetRadio().Pursuit();
    // Native UpdatePoliceVehicles counts LocalPlayer among the racers. The
    // 0x800 flag selects singular/plural at 717EC8 and 7183C4.
    int nearbyRacers = 0;
    const float rangeSquared = m_config.m_fDetectionRange * m_config.m_fDetectionRange;
    for (int i = 0; i < m_pursuitComponent.Pursuit().TargetCount(); ++i)
    {
        const auto& target = m_pursuitComponent.Pursuit().GetTargets()[i];
        if (
        target.simable != m_pursuitComponent.PlayerSimable() && !target.arrestedInFreeRoam &&
        m_targetingComponent.IsCurrentWorldTarget(target) && target.distanceToPlayerSquared <= rangeSquared)
        {
            ++nearbyRacers;
        }
    }
    auto& flags = game::Field<std::uint32_t>(soundAi, game::layout::SoundAiFlags);
    flags = nearbyRacers > 1 ? flags | 0x800u : flags & ~0x800u;
    g_pGame->pAI->pSoundAI->SynchronizePlayerContext(
        m_pursuitComponent.Player().GetSoundRegistration().Activity(),
        m_pursuitComponent.Player().GetSoundRegistration().VoiceActor(),
        pursuit,
        m_pursuitComponent.Player().GetVehicle(),
        PlayerHasPursuitSight(pursuit)
    );
}
} // namespace cpa::runtime
