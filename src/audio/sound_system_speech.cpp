#include "audio/speech/speech_objects.hpp"
#include "platform/mw05/types.hpp"
#include "audio/sound_system.hpp"
#include "game/game.hpp"

#include "audio/audio_constants.hpp"
#include "audio/music/police_pursuit_music.hpp"
#include "core/core_constants.hpp"
#include "core/numeric_constants.hpp"
#include "platform/game_memory.hpp"
#include "core/vector3.hpp"
#include "game/game_hooks.hpp"
#include "game/police_hook_state.hpp"
#include "hud/hud_system.hpp"
#include "platform/mw05/native.hpp"
#include "pursuit/pursuit.hpp"
#include "race/race_status.hpp"
#include "vehicle/vehicle.hpp"
#include "pursuit/pursuit_system.hpp"
#include "pursuit/targeting_component.hpp"
#include "pursuit/pursuit_target.hpp"
#include "race/race_system.hpp"
#include "game/police_configuration.hpp"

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

void CSoundSystem::SynchronizePlayerSoundAiRegistration(
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    bool registrationAllowed
)
{
    const bool shouldRegister = registrationAllowed && g_pGame->pWorld->IsAvailable();
    const DWORD now = GetTickCount();
    native::AICopManager* manager = g_pGame->pAI->GetCopManager().GetNativeObject();
    native::IActivity* desiredActivity = shouldRegister ? PlayerVoice().ResolveActivity(manager) : nullptr;
    const bool sameRejectedIdentity = shouldRegister && !PlayerVoice().IsRegistered() && desiredActivity &&
                                      desiredActivity == g_pGame->pPlayer->PolicePlayer().GetDiagnostics().
                                                                  m_pRejectedSoundActivity && playerVehicle == g_pGame->
                                      pPlayer->PolicePlayer().GetDiagnostics().m_pRejectedSoundVehicle && playerSimable
                                      == g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_pRejectedSoundSimable;
    if (sameRejectedIdentity)
    {
        return;
    }
    if (shouldRegister && !PlayerVoice().IsRegistered() && static_cast<LONG>(
            g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_dwNextSoundRegistrationAttempt - now) > 0)
    {
        return;
    }

    int rosterBefore = -1;
    g_pGame->pAI->ReadPoliceRoster(manager, nullptr, nullptr, &rosterBefore);
    const auto update = PlayerVoice().Synchronize(manager, playerVehicle, playerSimable, shouldRegister);
    int rosterAfter = -1;
    g_pGame->pAI->ReadPoliceRoster(manager, nullptr, nullptr, &rosterAfter);
    LogPlayerSoundAiRegistration(update, rosterBefore, rosterAfter);

    if (update.attachSucceeded)
    {
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_dwNextSoundRegistrationAttempt = 0;
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_pRejectedSoundActivity = nullptr;
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_pRejectedSoundVehicle = nullptr;
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_pRejectedSoundSimable = nullptr;
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bSoundRegistrationFailed = false;
        g_pGame->pPlatform->LogMessage(
            "PlayerCar registered as a native EAXCop radio actor " "outside AICopManager AI roster"
        );
        return;
    }
    if (!shouldRegister)
    {
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_dwNextSoundRegistrationAttempt = 0;
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_pRejectedSoundActivity = nullptr;
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_pRejectedSoundVehicle = nullptr;
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_pRejectedSoundSimable = nullptr;
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bSoundRegistrationFailed = false;
        return;
    }
    if (update.activityUnavailable)
    {
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_dwNextSoundRegistrationAttempt =
        now + kSoundRegistrationRetryMs;
        if (!g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bSoundRegistrationFailed)
        {
            g_pGame->pPlatform->LogMessage(
                "SoundAI activity unavailable or vtable mismatch; " "player voice-unit registration will retry"
            );
            g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bSoundRegistrationFailed = true;
        }
    }
    else if (update.attachAttempted && update.activityAttachSucceeded && !update.attachSucceeded)
    {
        // AddNewCop may temporarily have no available voice. Retry on the
        // normal registration interval instead of rejecting this car forever.
        auto& diagnostics = g_pGame->pPlayer->PolicePlayer().GetDiagnostics();
        diagnostics.m_dwNextSoundRegistrationAttempt = now + kSoundRegistrationRetryMs;
        diagnostics.m_pRejectedSoundActivity = nullptr;
        diagnostics.m_pRejectedSoundVehicle = nullptr;
        diagnostics.m_pRejectedSoundSimable = nullptr;
        if (!diagnostics.m_bSoundRegistrationFailed)
        {
            g_pGame->pPlatform->LogMessage("SoundAI has no PlayerCar EAXCop actor; voice registration will retry");
            diagnostics.m_bSoundRegistrationFailed = true;
        }
    }
    else if (update.attachAttempted && !update.attachSucceeded)
    {
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_dwNextSoundRegistrationAttempt = 0;
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_pRejectedSoundActivity = update.activity;
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_pRejectedSoundVehicle = playerVehicle;
        g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_pRejectedSoundSimable = playerSimable;
        if (!g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bSoundRegistrationFailed)
        {
            g_pGame->pPlatform->LogMessage(
                "SoundAI rejected PlayerCar Attach; retry suppressed "
                "until the activity or PlayerCar identity changes"
            );
            g_pGame->pPlayer->PolicePlayer().GetDiagnostics().m_bSoundRegistrationFailed = true;
        }
    }
}

// Borrowed identities captured for one synchronization pass only.
struct CSoundSystem::RadioContext
{
    native::IActivity* soundActivity;
    native::EAXCop* voiceActor;
    native::IPursuit* pursuit;
    bool active;
    bool playerHasSight;
    bool cooldown;
    bool offenderBusted;
};

void CSoundSystem::SynchronizePoliceRadioContext()
{
    const auto context = CaptureRadioContext();
    const auto update = PrepareRadioContext(context);
    const auto promotion = PromoteRadioContext(context);
    // Publish heat/sight only after the selected pursuit owns the native slots.
    const bool contextReady = SynchronizePlayerSpeechContext(pSpeech->ResolvePrimary(context.soundActivity));
    ScheduleRadioReports(context, update, contextReady);
    LogRadioPromotion(promotion);
    DispatchRadioRegainVisual(context, update, promotion);
    LogRadioUpdate(context, update);
    if (!Radio().IsActive())
    {
        ResetRadioDiagnostics();
    }
}

CSoundSystem::RadioContext CSoundSystem::CaptureRadioContext()
{
    native::IActivity* soundActivity = PlayerVoice().Activity();
    native::EAXCop* voiceActor = PlayerVoice().VoiceActor();
    native::IPursuit* pursuit = g_pGame->pPursuit->GetPursuit(g_pGame->pPursuit->Pursuit().NativePursuit()).IsValid()
                                    ? g_pGame->pPursuit->Pursuit().NativePursuit()
                                    : nullptr;
    const bool active = g_pGame->pPursuit->PlayerPursuitPresentationActive();
    const bool playerHasSight = active && PlayerHasPursuitSight(pursuit);
    const bool cooldown = active && pursuit && g_pGame->pPursuit->GetPursuit(pursuit).IsInCooldown();
    const bool offenderBusted = pursuit && (g_pGame->pPursuit->GetPursuit(pursuit).IsPerpBusted() || g_pGame->pPursuit->
                                            GetPursuit(pursuit).GetPursuitStatus() == PursuitStatus::Busted);
    return {soundActivity, voiceActor, pursuit, active, playerHasSight, cooldown, offenderBusted};
}

PoliceRadioStateUpdate CSoundSystem::PrepareRadioContext(const RadioContext& context)
{
    SynchronizePlayerSpeechContext(pSpeech->ResolvePrimary(context.soundActivity));
    if (context.offenderBusted)
    {
        const auto* target = g_pGame->pPursuit->pTargeting->FindPursuitTarget(
            g_pGame->pPursuit->GetPursuit(context.pursuit).GetTargetSimable()
        );
        native::SoundAI* soundAi = pSpeech->ResolvePrimary(context.soundActivity);
        if (soundAi && target && target->lastPursuitHeat >= 1.0f)
        {
            game::Field<int>(soundAi, game::layout::SoundAiHeat) = static_cast<int>(target->lastPursuitHeat);
        }
    }
    return Radio().Synchronize(
        context.soundActivity,
        context.voiceActor,
        context.pursuit,
        context.active,
        context.cooldown,
        context.offenderBusted,
        GetTickCount()
    );
}

PoliceRadioPromotion CSoundSystem::PromoteRadioContext(const RadioContext& context)
{
    // SoundAI::UpdateStateMachines calls SyncPursuit only when one of its
    // existing pursuit pointers fails a native predicate. With multiple
    // AI racers, both pointers can remain valid while naming a different
    // pursuit, so the conditional callsite hook never gets another chance
    // to promote PlayerCar's selected target. Maintain the two native
    // slots here every gameplay frame, immediately before MusicFlow reads
    // them below.
    native::SoundAI* soundAi = pSpeech->ResolvePrimary(context.soundActivity);
    return Radio().PromoteAfterNativeSync(soundAi);
}

void CSoundSystem::ScheduleRadioReports(
    const RadioContext& context,
    const PoliceRadioStateUpdate& update,
    bool contextReady
)
{
    const DWORD reportNow = GetTickCount();
    if (!context.active || !context.cooldown || context.offenderBusted || State().m_pLostVisualPursuit != context.
        pursuit)
    {
        State().m_pLostVisualPursuit = context.active && context.cooldown && !context.offenderBusted
                                           ? context.pursuit
                                           : nullptr;
        State().m_dwNextLostVisualAttempt = 0;
        State().m_bLostVisualQueued = false;
    }
    if (contextReady && context.active && context.cooldown && !context.offenderBusted && !State().m_bLostVisualQueued &&
        static_cast<LONG>(reportNow - State().m_dwNextLostVisualAttempt) >= 0 && pSpeech->IsSupportedVoiceActor(
            context.voiceActor
        ))
    {
        // Request the native line on entering search, without waiting for
        // the next native actor observation. Retry a rejected queue request.
        OnEaxCopLostVisual(context.voiceActor);
        State().m_dwNextLostVisualAttempt = reportNow + 1000u;
    }
    Radio().InstallNativeReportObservers();
    if (contextReady && context.active && context.playerHasSight && !context.cooldown && !context.offenderBusted)
    {
        Radio().QueueVehicleReport(context.soundActivity, reportNow);
    }
    if (update.targetSwitchReacquired)
    {
        Radio().QueueReport(nfs::PoliceSpeechEvent::PrimaryEngage, context.pursuit, reportNow);
    }
    Radio().SynchronizeReports(context.soundActivity, context.voiceActor, reportNow, context.playerHasSight);
    if (contextReady && context.active && Radio().DispatchPoliceTactic(
            context.soundActivity,
            context.voiceActor,
            reportNow
        ))
    {
        State().m_dwNextLocationReport = reportNow + 10000u;
        g_pGame->pPlatform->LogMessage("PlayerCar native police tactic report accepted by speech queue");
    }
    if (!context.active)
    {
        State().m_pLocationPursuit = nullptr;
        State().m_dwNextLocationReport = 0;
    }
    else if (State().m_pLocationPursuit != context.pursuit)
    {
        State().m_pLocationPursuit = context.pursuit;
        State().m_dwNextLocationReport = reportNow + 15000u;
    }
    else if (context.playerHasSight && !context.cooldown && !context.offenderBusted && static_cast<LONG>(
                 reportNow - State().m_dwNextLocationReport) >= 0)
    {
        const bool invoked = pSpeech->DispatchLocationReport(
            context.soundActivity,
            context.voiceActor,
            context.pursuit
        );
        State().m_dwNextLocationReport = reportNow + (invoked ? 20000u : 1000u);
        if (invoked)
        {
            g_pGame->pPlatform->LogMessage(
                "PlayerCar native location/direction report requested for selected offender"
            );
        }
    }
}

void CSoundSystem::LogRadioPromotion(const PoliceRadioPromotion& promotion)
{
    if (promotion.promoted)
    {
        m_radioDiagnostics.m_pRadioPromotionFailure = nullptr;
        if (m_radioDiagnostics.m_pRadioPromotedPursuit != promotion.selectedPursuit)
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
            g_pGame->pPlatform->LogMessage(line);
            m_radioDiagnostics.m_pRadioPromotedPursuit = promotion.selectedPursuit;
        }
    }
}

void CSoundSystem::DispatchRadioRegainVisual(
    const RadioContext& context,
    const PoliceRadioStateUpdate& update,
    const PoliceRadioPromotion& promotion
)
{
    if ((update.targetReacquired || update.targetSwitchReacquired) && promotion.promoted)
    {
        const auto visual = pSpeech->DispatchRegainVisual(context.soundActivity, context.voiceActor, context.pursuit);
        static constexpr std::size_t kLineCapacity = 512;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "PlayerCar native RegainVisual: pursuit=%p actor=%p " "invoked=%ld context=%ld focus=%ld actors=%ld "
            "reason=%s",
            context.pursuit,
            visual.actor,
            visual.invoked ? 1 : 0,
            visual.pursuitContextMatched ? 1 : 0,
            visual.focus,
            visual.voiceActorCount,
            update.targetSwitchReacquired ? "target-switch" : "cooldown-recovery"
        );
        g_pGame->pPlatform->LogMessage(line);
    }
}

void CSoundSystem::LogRadioUpdate(const RadioContext& context, const PoliceRadioStateUpdate& update)
{
    if (update.outcomeHoldStarted)
    {
        static constexpr std::size_t kLineCapacity = 176;
        char line[kLineCapacity]{};
        wsprintfA(line, "police radio retaining busted pursuit outcome: " "pursuit=%p", context.pursuit);
        g_pGame->pPlatform->LogMessage(line);
    }
    if (update.bustedOutcome.dispatched)
    {
        static constexpr std::size_t kLineCapacity = 256;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "PlayerCar Arrest_Arrest accepted by native speech queue: "
            "pursuit=%p previousState=%ld previousFocus=%ld " "actors=%ld",
            context.pursuit,
            update.bustedOutcome.previousState,
            update.bustedOutcome.previousFocus,
            update.bustedOutcome.voiceActorCount
        );
        g_pGame->pPlatform->LogMessage(line);
    }
    if (update.bustedOutcome.inspected && !update.bustedOutcome.dispatched)
    {
        char line[256]{};
        wsprintfA(
            line,
            "PlayerCar Arrest_Arrest retry: actor=%p registered=%ld method=%ld invoked=%ld actors=%ld",
            context.voiceActor,
            update.bustedOutcome.actorRegistered ? 1L : 0L,
            update.bustedOutcome.methodSupported ? 1L : 0L,
            update.bustedOutcome.attempted ? 1L : 0L,
            update.bustedOutcome.voiceActorCount
        );
        g_pGame->pPlatform->LogMessage(line);
    }
    if (update.roadblock.invoked)
    {
        static constexpr std::size_t kLineCapacity = 224;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native RoadblockFlow radio update invoked: " "pursuit=%p flow=%p flags=%08lX->%08lX",
            context.pursuit,
            update.roadblock.flow,
            update.roadblock.flagsBefore,
            update.roadblock.flagsAfter
        );
        g_pGame->pPlatform->LogMessage(line);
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
        g_pGame->pPlatform->LogMessage(line);
    }
    if (update.startReport.dispatched)
    {
        static constexpr std::size_t kLineCapacity = 320;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native PlayerCar pursuit-start radio report " "dispatched: pursuit=%p actor=%p state=%ld->%ld "
            "pursuitState=%ld focus=%ld actors=%ld leader=%ld " "setup=%p stage=%ld->%ld dispatch=%p",
            context.pursuit,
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
        g_pGame->pPlatform->LogMessage(line);
    }
    else if (update.startReport.actor && update.startReport.leaderAttempted)
    {
        static constexpr std::size_t kLineCapacity = 288;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "native PlayerCar pursuit-start radio report " "rejected: pursuit=%p actor=%p state=%ld->%ld "
            "pursuitState=%ld actors=%ld leader=%ld/%ld " "setup=%p stage=%ld->%ld dispatch=%p/%ld",
            context.pursuit,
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
        g_pGame->pPlatform->LogMessage(line);
    }
    if (update.outcomeHoldFinished)
    {
        g_pGame->pPlatform->LogMessage(
            update.outcomeWasDispatched
                ? "police radio arrest report hold finished after queue acceptance; " "terminal state remains latched"
                : "police radio busted outcome unavailable; " "no native voice actor accepted the report"
        );
    }
    if (update.outcomeStateReleased)
    {
        g_pGame->pPlatform->LogMessage(
            "police radio released busted outcome after SoundAI " "detached the completed pursuit"
        );
    }
    if (update.cooldownRecovery.restored)
    {
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "police radio target reacquired: " "pursuit=%p focus=%ld->%ld",
            context.pursuit,
            update.cooldownRecovery.previousFocus,
            update.cooldownRecovery.focus
        );
        g_pGame->pPlatform->LogMessage(line);
    }
    if (update.targetSwitchCompleted)
    {
        static constexpr std::size_t kLineCapacity = 192;
        char line[kLineCapacity]{};
        wsprintfA(line, "police radio context retargeted without " "ending operation: pursuit=%p", context.pursuit);
        g_pGame->pPlatform->LogMessage(line);
    }
    if (update.targetSwitchExpired)
    {
        g_pGame->pPlatform->LogMessage("police radio target-switch hand-off expired");
    }
}

void CSoundSystem::StopPolicePursuitMusic(bool preserveContinuation)
{
    if (preserveContinuation && g_pGame->pPursuit->PursuitContinuation().IsPending())
    {
        // The race-scoped pursuit is being replaced, not completed.
        // Keep the score lease until Free Roam confirms or cancels it.
        return;
    }
    const auto update = PursuitMusic().Stop();
    const auto nativeUpdate = pMusic->Synchronize(PlayerVoice().Activity(), update);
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
        g_pGame->pPlatform->LogMessage(line);
    }
}

void CSoundSystem::SynchronizePolicePursuitMusic(native::IVehicle* playerVehicle, bool policeArrestRace)
{
    if (g_pGame->pPursuit->PursuitContinuation().IsPending())
    {
        // Do not publish the outgoing world's pursuit pointers or release
        // its music while the continuation resolves and rejoins the target.
        return;
    }
    const bool pursuitActive = g_pGame->pPursuit->PlayerPursuitPresentationActive();
    native::IPursuit* pursuit = pursuitActive && g_pGame->pPursuit->GetPursuit(g_pGame->pPlayer->Session().activePursuit).
                                                          IsValid()
                                    ? g_pGame->pPlayer->Session().activePursuit
                                    : nullptr;
    native::ISimable* target = pursuit ? g_pGame->pPlayer->Session().activeTarget : nullptr;

    SPolicePursuitMusicContext context{};
    // Operation is an address-only identity, never a dereferenced game object.
    // Assign separately: the native race and vehicle types are unrelated.
    if (policeArrestRace)
    {
        context.m_pOperation = g_pGame->pRace->RaceParameters();
    }
    else
    {
        context.m_pOperation = playerVehicle;
    }
    context.m_pPursuit = pursuit;
    context.m_pTarget = target;
    context.m_bRuntimeActive = g_pGame->pPursuit->PoliceRuntimeHooksActive();
    context.m_bPursuitConfirmed = pursuitActive;
    context.m_bJoinPending = g_pGame->pPlayer->Session().IsJoining();
    context.m_bKeepBetweenTargets = g_pGame->pPursuit->Pursuit().GetTargetSelector().IsInProgress();
    context.m_bRaceOperation = policeArrestRace;
    // Ordinary races still classify PlayerCar as a racer. Their exit can
    // replace the score even when the police-only race rules are disabled.
    context.m_bRaceWorld = !g_pGame->pRace->GetStatus().IsFreeroam();
    if (pursuit && target)
    {
        const auto nativePursuit = g_pGame->pPursuit->GetPursuit(pursuit);
        PursuitTargetContext* targetContext = g_pGame->pPursuit->pTargeting->FindPursuitTarget(target);
        // Consume the same per-frame observation exposed by the player's
        // IPursuitAI bridge.  Recomputing against the periodically cached
        // target context here made radio, music and pursuit AI disagree.
        const bool playerHasSight = PlayerHasPursuitSight(pursuit);
        const auto policeVehicle = g_pGame->pVehicles->GetVehicle(playerVehicle);
        const auto targetVehicle = g_pGame->pVehicles->GetVehicle(
            targetContext
                ? targetContext->vehicle
                : g_pGame->pVehicles->GetSimable(target).GetVehicle().GetNativeObject()
        );
        const Vector3* policePosition = policeVehicle.GetPosition();
        const Vector3* targetPosition = targetVehicle.GetPosition();
        context.m_fDistanceToTargetSquared = policePosition && targetPosition
                                                 ? DistanceSquared(*policePosition, *targetPosition)
                                                 : targetContext
                                                 ? targetContext->distanceToPlayerSquared
                                                 : 0.0f;
        context.m_fArrestProgress = nativePursuit.GetArrestProgress();
        context.m_fPoliceSpeed = policeVehicle.GetAbsoluteSpeed();
        context.m_fTargetSpeed = targetVehicle.GetAbsoluteSpeed();
        context.m_bTargetInSight = playerHasSight;
        context.m_bPursuitInCooldown = nativePursuit.IsInCooldown();
        context.m_bTargetBusted = nativePursuit.IsPerpBusted();
    }

    const auto update = PursuitMusic().Synchronize(context);
    const auto nativeUpdate = pMusic->Synchronize(PlayerVoice().Activity(), update);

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
        g_pGame->pPlatform->LogMessage(line);
    }
}

void CSoundSystem::SynchronizePoliceBullhorn(native::IVehicle* playerVehicle, DWORD now)
{
    native::IPursuit* pursuit = g_pGame->pPursuit->GetPursuit(g_pGame->pPlayer->Session().activePursuit).IsValid()
                                    ? g_pGame->pPlayer->Session().activePursuit
                                    : nullptr;
    const bool pursuitActive = g_pGame->pPlatform->Configuration().m_bBullhornEnabled && g_pGame->pPursuit->
                               PlayerPursuitPresentationActive() && pursuit;

    native::IVehicle* targetVehicle = nullptr;
    float distanceSquared = 0.0f;
    bool commandEligible = false;
    auto* activeTarget = pursuitActive
                             ? g_pGame->pPursuit->pTargeting->FindPursuitTarget(
                                 g_pGame->pPlayer->Session().activeTarget
                             )
                             : nullptr;
    if (activeTarget && !g_pGame->pPursuit->GetPursuit(pursuit).IsInCooldown() && g_pGame->pPursuit->pTargeting->
        IsRacerDetected(activeTarget->vehicle))
    {
        targetVehicle = activeTarget->vehicle;
        const Vector3* playerPosition = g_pGame->pVehicles->GetVehicle(playerVehicle).GetPosition();
        const Vector3* targetPosition = g_pGame->pVehicles->GetVehicle(targetVehicle).GetPosition();
        if (targetVehicle && g_pGame->pVehicles->GetVehicle(targetVehicle).IsActive() && !g_pGame->pVehicles->
            GetVehicle(targetVehicle).IsDestroyed() && playerPosition && targetPosition)
        {
            distanceSquared = DistanceSquared(*playerPosition, *targetPosition);
            commandEligible = distanceSquared <= g_pGame->pPlatform->Configuration().m_fBullhornRange * g_pGame->
                              pPlatform->Configuration().m_fBullhornRange;
        }
    }

    const auto update = Bullhorn().Synchronize(
        PlayerVoice().Activity(),
        PlayerVoice().VoiceActor(),
        pursuit,
        pursuitActive,
        commandEligible,
        now
    );
    if (update.pursuitChanged)
    {
        g_pGame->pPursuit->Pursuit().GetDiagnostics().m_pBullhornFailure = nullptr;
    }
    if (update.speech.invoked)
    {
        const int distanceMeters = static_cast<int>(std::sqrt(distanceSquared) + numeric::PositiveIntegerRoundingBias);
        const int targetSpeedKph = targetVehicle
                                       ? static_cast<int>(
                                           g_pGame->pVehicles->GetVehicle(targetVehicle).GetAbsoluteSpeed() *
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
            g_pGame->pPlayer->Session().activeTarget,
            distanceMeters,
            targetSpeedKph,
            update.speech.actorState,
            update.speech.voiceActorCount,
            update.speech.setupInvoked ? 1 : 0
        );
        g_pGame->pPlatform->LogMessage(line);
        g_pGame->pPursuit->Pursuit().GetDiagnostics().m_pBullhornFailure = nullptr;
    }
    else if (update.retryScheduled && g_pGame->pPursuit->Pursuit().GetDiagnostics().m_pBullhornFailure != pursuit)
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
        g_pGame->pPlatform->LogMessage(line);
        g_pGame->pPursuit->Pursuit().GetDiagnostics().m_pBullhornFailure = pursuit;
    }
    if (!pursuitActive)
    {
        g_pGame->pPursuit->Pursuit().GetDiagnostics().m_pBullhornFailure = nullptr;
    }
}

void CSoundSystem::SynchronizeSuspectObservations(DWORD now)
{
    native::IPursuit* pursuit = g_pGame->pPursuit->GetPursuit(g_pGame->pPlayer->Session().activePursuit).IsValid()
                                    ? g_pGame->pPlayer->Session().activePursuit
                                    : nullptr;
    const bool pursuitActive = g_pGame->pPursuit->PlayerPursuitPresentationActive() && pursuit && !g_pGame->pPursuit->
                               GetPursuit(pursuit).IsInCooldown() && !g_pGame->pPursuit->GetPursuit(pursuit).IsPerpBusted()
                               && Radio().AllowsObservationSpeech(now);
    auto* target = pursuitActive
                       ? g_pGame->pPursuit->pTargeting->FindPursuitTarget(g_pGame->pPlayer->Session().activeTarget)
                       : nullptr;

    const auto update = g_pGame->pPursuit->Pursuit().GetSuspectObservations().Synchronize(
        PlayerVoice().Activity(),
        PlayerVoice().VoiceActor(),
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
    g_pGame->pPlatform->LogMessage(line);
}

void CSoundSystem::OnSoundAiSyncPursuit(native::SoundAI* soundAi)
{
    if (!g_pGame->pPlatform->Hooks().m_pSoundAiSyncPursuit)
    {
        return;
    }
    if (!g_pGame->pPursuit->PoliceRuntimeHooksActive())
    {
        // GRaceStatus enters loading before PlayerCar and mPlayMode are
        // replaced. Do not restore the promoted pursuit after native
        // SoundAI has begun detaching the outgoing world.
        Radio().Clear();
        m_radioDiagnostics.m_pRadioPromotedPursuit = nullptr;
        m_radioDiagnostics.m_pRadioPromotionFailure = nullptr;
        g_pGame->pPlatform->Hooks().m_pSoundAiSyncPursuit(soundAi);
        return;
    }
    Radio().RestoreOutcomeVoiceContext(soundAi, nullptr);
    g_pGame->pPlatform->Hooks().m_pSoundAiSyncPursuit(soundAi);
    Radio().RestoreOutcomeVoiceContext(soundAi, nullptr);

    const auto promotion = Radio().PromoteAfterNativeSync(soundAi);
    if (promotion.promoted)
    {
        m_radioDiagnostics.m_pRadioPromotionFailure = nullptr;
        if (m_radioDiagnostics.m_pRadioPromotedPursuit != promotion.selectedPursuit)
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
            g_pGame->pPlatform->LogMessage(line);
            m_radioDiagnostics.m_pRadioPromotedPursuit = promotion.selectedPursuit;
        }
        return;
    }

    if (promotion.attempted && m_radioDiagnostics.m_pRadioPromotionFailure != promotion.selectedPursuit)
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
        g_pGame->pPlatform->LogMessage(line);
        m_radioDiagnostics.m_pRadioPromotionFailure = promotion.selectedPursuit;
    }
}

void CSoundSystem::OnSoundAiUpdateVoiceActors(native::SoundAI* soundAi)
{
    if (!g_pGame->pPlatform->Hooks().m_pSoundAiUpdateVoiceActors)
    {
        return;
    }
    // Native actor updates may report a lost suspect as soon as the target
    // disappears. Publish a retained arrest before that pass, not only after.
    // UpdatePerpVehicle has just published LocalPlayer speed/position. Native
    // reports can be emitted during this pass, so replacing telemetry only
    // afterwards lets a stationary police car select the stopped-perp variant.
    if (pSpeech->ResolvePrimary(PlayerVoice().Activity()) == soundAi)
    {
        if (g_pGame->pPursuit->PoliceRuntimeHooksActive())
        {
            g_pGame->pPursuit->pTargeting->UpdatePlayerPursuitObservation(GetTickCount());
        }
        SynchronizePlayerSpeechContext(soundAi);
    }
    Radio().RestoreOutcomeVoiceContext(soundAi, nullptr);
    g_pGame->pPlatform->Hooks().m_pSoundAiUpdateVoiceActors(soundAi);
    // LocalPlayer telemetry and the AI-only actor pass have now finished.
    // Publish the selected offender before the native speech scheduler.
    if (pSpeech->ResolvePrimary(PlayerVoice().Activity()) == soundAi)
    {
        SynchronizePlayerSpeechContext(soundAi);
        Radio().RestoreOutcomeVoiceContext(soundAi, PlayerVoice().VoiceActor());
        // This is an additional opportunity before the scheduler. BUSTED
        // skips this entire native pass; Radio::Synchronize owns delivery
        // independently of UpdateVoiceActors once arrest is latched.
        const auto outcome = Radio().DispatchPendingOutcome(
            PlayerVoice().Activity(),
            PlayerVoice().VoiceActor(),
            GetTickCount()
        );
        if (outcome.dispatched)
        {
            g_pGame->pPlatform->LogMessage(
                "PlayerCar arrest report accepted by native speech queue after actor update"
            );
        }
    }
}

void CSoundSystem::OnSoundAiUpdatePoliceVehicles(native::SoundAI* soundAi)
{
    if (!g_pGame->pPlatform->Hooks().m_pSoundAiUpdatePoliceVehicles)
    {
        return;
    }

    // Preserve the complete native observation pass first. PlayerCar is
    // then folded into the same minimum-distance value as an additional
    // police unit; every other AI-cop contribution remains untouched.
    g_pGame->pPlatform->Hooks().m_pSoundAiUpdatePoliceVehicles(soundAi);
    if (!g_pGame->pPursuit->PoliceRuntimeHooksActive() || !g_pGame->pPursuit->PlayerPursuitPresentationActive() || !
        g_pGame->pPlatform->pMemory->IsReadable(
            soundAi,
            game::layout::SoundAiCopObservationCount + sizeof(std::uint16_t)
        ))
    {
        return;
    }

    native::IPursuit* pursuit = g_pGame->pPlayer->Session().activePursuit;
    const auto* soundPursuit = nfs::SoundAIView(soundAi).GetPursuit();
    const auto* soundAiPursuit = nfs::SoundAIView(soundAi).GetAiPursuit();
    if ((pursuit != soundPursuit && pursuit != soundAiPursuit) || !g_pGame->pPursuit->GetPursuit(pursuit).IsValid())
    {
        return;
    }

    const auto playerVehicle = g_pGame->pVehicles->GetVehicle(g_pGame->pPlayer->PolicePlayer().GetVehicle());
    const IVehicleView targetVehicle = g_pGame->pVehicles->GetSimable(
        g_pGame->pPursuit->GetPursuit(pursuit).GetTargetSimable()
    ).GetVehicle();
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

void CSoundSystem::OnMusicFlowSetControl(native::MusicFlow* musicFlow, const void* message)
{
    if (!g_pGame->pPlatform->Hooks().m_pMusicFlowSetControl)
    {
        return;
    }
    std::uint8_t overridden[game::layout::MusicControlMessageSize]{};
    const void* effectiveMessage = message;
    if (pMusic->OverridePursuitControl(musicFlow, message, overridden, sizeof(overridden)))
    {
        effectiveMessage = overridden;
    }
    g_pGame->pPlatform->Hooks().m_pMusicFlowSetControl(musicFlow, effectiveMessage);
}

void CSoundSystem::OnMusicFlowStopInteractive(native::MusicFlow* musicFlow)
{
    if (!g_pGame->pPlatform->Hooks().m_pMusicFlowStopInteractive)
    {
        return;
    }
    if (pMusic->ShouldHoldInteractiveScore(musicFlow))
    {
        g_pGame->pPlatform->LogMessage("blocked native MusicFlow pursuit-score stop during active police pursuit");
        return;
    }
    g_pGame->pPlatform->Hooks().m_pMusicFlowStopInteractive(musicFlow);
}

void CSoundSystem::OnMusicFlowStartLicensed(native::MusicFlow* musicFlow, std::uint32_t eventId)
{
    if (!g_pGame->pPlatform->Hooks().m_pMusicFlowStartLicensed)
    {
        return;
    }
    if (pMusic->ShouldHoldInteractiveScore(musicFlow))
    {
        static constexpr std::size_t kLineCapacity = 176;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "blocked licensed MusicFlow takeover during active police pursuit: event=%08lX",
            static_cast<DWORD>(eventId)
        );
        g_pGame->pPlatform->LogMessage(line);
        return;
    }
    g_pGame->pPlatform->Hooks().m_pMusicFlowStartLicensed(musicFlow, eventId);
}

void CSoundSystem::OnEaxCopLostVisual(native::EAXCop* eaxCop)
{
    if (!g_pGame->pPlatform->Hooks().m_pEaxCopLostVisual)
    {
        return;
    }
    const DWORD now = GetTickCount();
    const bool explicitHold = m_audioState.m_dwSuppressLostVisualUntil != 0 && static_cast<LONG>(
                                  m_audioState.m_dwSuppressLostVisualUntil - now) > 0;
    native::IPursuit* pursuit = g_pGame->pPursuit->Pursuit().NativePursuit();
    const bool busted = g_pGame->pPursuit->GetPursuit(pursuit).IsValid() && (
                            g_pGame->pPursuit->GetPursuit(pursuit).IsPerpBusted() || g_pGame->pPursuit->GetPursuit(pursuit).
                            GetPursuitStatus() == PursuitStatus::Busted);
    const bool positivePlayerObservation = g_pGame->pPursuit->PlayerPursuitPresentationActive() && g_pGame->pPursuit->
                                           GetPursuit(pursuit).IsValid() && !g_pGame->pPursuit->GetPursuit(pursuit).
                                           IsPerpBusted() && PlayerHasPursuitSight(pursuit);
    if (g_pGame->pPursuit->PoliceRuntimeHooksActive() && (
            busted || explicitHold || positivePlayerObservation || g_pGame->pPursuit->Pursuit().GetTargetSelector().
                                                                            IsInProgress() || Radio().
            ShouldSuppressLostVisual(now)))
    {
        g_pGame->pPlatform->LogMessage(
            positivePlayerObservation
                ? "suppressed contradictory EAXCop LostVisual while player has direct pursuit sight"
                : "suppressed contradictory EAXCop LostVisual during arrest/target hand-off"
        );
        return;
    }
    const bool playerSearchReport = g_pGame->pPursuit->PoliceRuntimeHooksActive() && eaxCop == PlayerVoice().
                                    VoiceActor() && State().m_pLostVisualPursuit == pursuit && g_pGame->pPursuit->GetPursuit(
                                        pursuit
                                    ).IsValid() && g_pGame->pPursuit->GetPursuit(pursuit).IsInCooldown();
    if (playerSearchReport && State().m_bLostVisualQueued)
    {
        return;
    }
    g_pGame->pPlatform->Hooks().m_pEaxCopLostVisual(eaxCop);
    if (playerSearchReport)
    {
        // 718C28 queues this descriptor. Acceptance, not the attempted call,
        // completes delivery for this cooldown episode.
        State().m_bLostVisualQueued = pSpeech->HasLostVisualReport(eaxCop);
    }
}

void CSoundSystem::LogPlayerSoundAiRegistration(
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
        g_pGame->pPlatform->LogMessage(line);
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
        g_pGame->pPlatform->LogMessage(line);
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
        g_pGame->pPlatform->LogMessage(line);
        if (update.activityAlreadyAttached)
        {
            g_pGame->pPlatform->LogMessage("SoundAI voice actor reused PlayerCar native " "IAttachable graph edge");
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
        g_pGame->pPlatform->LogMessage(line);
    }
}

bool CSoundSystem::PlayerHasPursuitSight(native::IPursuit* pursuit)
{
    if (!g_pGame->pPursuit->GetPursuit(pursuit).IsValid())
    {
        return false;
    }
    const auto nativePursuit = g_pGame->pPursuit->GetPursuit(pursuit);
    // The stock pursuit board already consumes these two native fields.
    // Use the same observation for radio and music, while retaining the
    // shared minimap visibility as an early positive signal between native
    // pursuit updates.
    // Native cooldown wins over a sight sample retained from the previous
    // pursuit tick. Reacquisition is published when the pursuit exits cooldown.
    return !nativePursuit.IsInCooldown() && (g_pGame->pPlayer->PolicePlayer().GetPursuitAI().canSeeTarget ||
                                             nativePursuit.IsPerpInSight());
}

bool CSoundSystem::SynchronizePlayerSpeechContext(native::SoundAI* soundAi)
{
    if (!g_pGame->pPursuit->PoliceRuntimeHooksActive() || !Radio().IsActive() || !soundAi || pSpeech->ResolvePrimary(
            PlayerVoice().Activity()
        ) != soundAi)
    {
        return false;
    }
    native::IPursuit* pursuit = Radio().Pursuit();
    // Native UpdatePoliceVehicles counts LocalPlayer among the racers. The
    // 0x800 flag selects singular/plural at 717EC8 and 7183C4.
    int nearbyRacers = 0;
    const float rangeSquared = g_pGame->pPlatform->Configuration().m_fDetectionRange * g_pGame->pPlatform->
                               Configuration().m_fDetectionRange;
    for (int i = 0; i < g_pGame->pPursuit->Pursuit().TargetCount(); ++i)
    {
        const auto& target = g_pGame->pPursuit->Pursuit().GetTargets()[i];
        if (target.simable != g_pGame->pPlayer->GetSimable().GetNativeObject() && !target.arrestedInFreeRoam && g_pGame
            ->pPursuit->pTargeting->IsCurrentWorldTarget(target) && target.distanceToPlayerSquared <= rangeSquared)
        {
            ++nearbyRacers;
        }
    }
    auto& flags = game::Field<std::uint32_t>(soundAi, game::layout::SoundAiFlags);
    flags = nearbyRacers > 1 ? flags | 0x800u : flags & ~0x800u;
    return pSpeech->SynchronizePlayerContext(
        PlayerVoice().Activity(),
        PlayerVoice().VoiceActor(),
        pursuit,
        g_pGame->pPlayer->PolicePlayer().GetVehicle(),
        PlayerHasPursuitSight(pursuit)
    );
}
} // namespace cpa::runtime
