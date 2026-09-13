#include "audio/police_radio_controller.hpp"
#include "game/game.hpp"
#include "nfs/mw05/types.hpp"

#include <windows.h>
#include <cmath>

#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/pursuit.hpp"

namespace cpa
{
namespace
{
constexpr std::uint32_t kBustedOutcomeHoldMilliseconds = 12000u;
constexpr std::uint32_t kTargetSwitchHoldMilliseconds = 5000u;
constexpr std::uint32_t kRoadblockReportTimeoutMilliseconds = 2500u;
constexpr std::uint32_t kRoadblockReportDedupeMilliseconds = 8000u;

bool DeadlinePending(std::uint32_t deadline, std::uint32_t now)
{
    return static_cast<std::int32_t>(deadline - now) > 0;
}
} // namespace

void PoliceRadioController::SetPursuit(native::IPursuit* pursuit, bool active)
{
    pursuit_.Exchange(pursuit);
    InterlockedExchange(&active_, active && pursuit ? 1L : 0L);
}

void PoliceRadioController::BeginTargetSwitch(native::IPursuit* currentPursuit, std::uint32_t now)
{
    if (!g_pGame->pAI->GetPursuit(currentPursuit).IsValid())
    {
        ForgetTargetSwitch();
        return;
    }

    // A player target change is one continuous police operation. Keep the
    // outgoing pursuit published while AICopManager moves PlayerCar to the
    // next offender; otherwise native SoundAI observes a one-frame null
    // pursuit and emits LostSuspect before the replacement task exists.
    SetPursuit(currentPursuit, true);
    targetSwitchSourcePursuit_ = currentPursuit;
    targetSwitchDeadline_ = now + kTargetSwitchHoldMilliseconds;
    targetSwitchPending_ = true;
    startReportPursuit_ = nullptr;
    startReportActor_ = nullptr;
    startReportPending_ = false;
    startContextPrepared_ = false;
}

void PoliceRadioController::QueueRoadblockReport(native::IPursuit* pursuit, std::uint32_t now)
{
    if (!g_pGame->pAI->GetPursuit(pursuit).IsValid())
    {
        return;
    }
    if (lastRoadblockPursuit_ == pursuit && static_cast<std::int32_t>(now - lastRoadblockReportAt_) < static_cast<
            std::int32_t>(kRoadblockReportDedupeMilliseconds))
    {
        return;
    }
    pendingRoadblockPursuit_ = pursuit;
    pendingRoadblockUntil_ = now + kRoadblockReportTimeoutMilliseconds;
}

void PoliceRadioController::Clear()
{
    ForgetOutcomeState();
    ForgetTargetSwitch();
    ForgetRoadblockReport();
    lastRoadblockPursuit_ = nullptr;
    lastRoadblockReportAt_ = 0;
    DeactivatePursuit();
}

PoliceRadioStateUpdate PoliceRadioController::Synchronize(
    native::IActivity* soundAiActivity,
    void* voiceActor,
    native::IPursuit* pursuit,
    bool pursuitActive,
    bool pursuitInCooldown,
    bool offenderBusted,
    std::uint32_t now
)
{
    PoliceRadioStateUpdate update{};
    const bool supportedPursuit = g_pGame->pAI->GetPursuit(pursuit).IsValid();

    if (pursuitActive && supportedPursuit && !offenderBusted)
    {
        const bool replacingOutcome = outcomePursuit_ != nullptr;
        if (replacingOutcome)
        {
            ForgetOutcomeState();
        }
        const bool pursuitChanged = replacingOutcome || !IsActive() || Pursuit() != pursuit;
        if (targetSwitchPending_)
        {
            // Whether the requested target succeeded or the caller restored
            // the old target, neither case starts a new police operation.
            // Rebind the native observation context without replaying the
            // pursuit-start exchange.
            if (pursuitChanged || pursuit == targetSwitchSourcePursuit_)
            {
                update.targetSwitchReacquired = pursuitChanged;
                ForgetTargetSwitch();
                update.targetSwitchCompleted = true;
                startReportPursuit_ = nullptr;
                startReportActor_ = nullptr;
                startReportPending_ = false;
                startContextPrepared_ = false;
            }
        }
        else if (pursuitChanged)
        {
            QueuePursuitStartReport(pursuit, voiceActor);
        }
        else if (startReportPending_ && startReportPursuit_ == pursuit && startReportActor_ != voiceActor)
        {
            // SoundAI registration can finish one HUD tick after native
            // pursuit creation. Retain the one-shot report until its EAXCop
            // actor becomes available.
            startReportActor_ = voiceActor;
        }

        if (!pursuitChanged && pursuitInCooldown_ && !pursuitInCooldown)
        {
            update.targetReacquired = true;
            update.cooldownRecovery = g_pGame->pSound->pSpeech->RestorePursuitAfterCooldown(soundAiActivity, pursuit);
        }
        pursuitInCooldown_ = pursuitInCooldown;
        SetPursuit(pursuit, true);

        if (pendingRoadblockPursuit_)
        {
            if (pendingRoadblockPursuit_ != pursuit || !DeadlinePending(pendingRoadblockUntil_, now))
            {
                ForgetRoadblockReport();
            }
            else
            {
                update.roadblock = g_pGame->pSound->pSpeech->DispatchRoadblockReport(soundAiActivity, pursuit);
                if (update.roadblock.invoked)
                {
                    lastRoadblockPursuit_ = pursuit;
                    lastRoadblockReportAt_ = now;
                    ForgetRoadblockReport();
                }
            }
        }

        if (startReportPending_ && startReportActor_ && startReportPursuit_ == pursuit)
        {
            if (!startContextPrepared_)
            {
                update.startContext = g_pGame->pSound->pSpeech->PreparePursuitStartContext(soundAiActivity, pursuit);
                startContextPrepared_ = update.startContext.prepared;
            }
        }

        if (startReportPending_ && startContextPrepared_ && startReportPursuit_ == pursuit && startReportActor_)
        {
            update.startReport = g_pGame->pSound->pSpeech->DispatchPursuitStartReport(
                soundAiActivity,
                startReportActor_,
                pursuit
            );
            // Consume after the native leader/report sequence was reached.
            // Until SoundAI publishes the promoted pursuit and leaves its
            // inactive state, this remains pending without touching game code.
            if (update.startReport.dispatched)
            {
                startReportPending_ = false;
                observationSpeechAfter_ = now + 10000u;
            }
        }
        return update;
    }

    if (targetSwitchPending_)
    {
        if (IsActive() && g_pGame->pAI->GetPursuit(Pursuit()).IsValid() && DeadlinePending(targetSwitchDeadline_, now))
        {
            // The old AIPursuit remains alive during the short native request
            // hand-off. Keep it selected until the replacement is attached so
            // radio/music state machines never see an artificial loss.
            return update;
        }
        ForgetTargetSwitch();
        update.targetSwitchExpired = true;
    }

    if (offenderBusted && supportedPursuit)
    {
        if (outcomePursuit_ != pursuit)
        {
            ForgetOutcomeState();
            outcomeActivity_ = soundAiActivity;
            outcomePursuit_ = pursuit;
            void* soundAi = g_pGame->pSound->pSpeech->ResolvePrimary(soundAiActivity);
            outcomeHeat_ = soundAi ? game::Field<int>(soundAi, game::layout::SoundAiHeat) : 1;
            outcomeHeat_ = outcomeHeat_ >= 1 && outcomeHeat_ <= 10 ? outcomeHeat_ : 1;
            outcomeDuration_ = g_pGame->pAI->GetPursuit(pursuit).GetPursuitDuration();
            if (!std::isfinite(outcomeDuration_) || outcomeDuration_ < 0.0f)
            {
                outcomeDuration_ = 0.0f;
            }
            outcomeHoldUntil_ = now + kBustedOutcomeHoldMilliseconds;
            outcomeHoldFinished_ = false;
            update.outcomeHoldStarted = true;
        }

        // Latch the native outcome before detachment or the next SoundAI
        // update. Waiting for DispatchPendingOutcome lets LostSuspect win
        // the race against the deferred arrest report.
        RestoreOutcomeVoiceContext(g_pGame->pSound->pSpeech->ResolvePrimary(soundAiActivity), voiceActor);

        if (!outcomeHoldFinished_ && DeadlinePending(outcomeHoldUntil_, now))
        {
            SetPursuit(outcomePursuit_, true);
            return update;
        }

        if (!outcomeHoldFinished_)
        {
            outcomeHoldFinished_ = true;
            update.outcomeHoldFinished = true;
            update.outcomeWasDispatched = outcomeDispatched_;
        }
        // The hold controls only how long the promoted pursuit remains active
        // for speech. Do not clear kTerminal/BUSTED here: SoundAI still keeps
        // this AI offender in mAIPursuit and would immediately classify the
        // completed pursuit as kLost, enqueueing a contradictory "lost"
        // report. The terminal markers are released only after SoundAI drops
        // both references or a new active pursuit supersedes this one.
        DeactivatePursuit();
        return update;
    }

    if (outcomePursuit_ && !outcomeHoldFinished_ && DeadlinePending(outcomeHoldUntil_, now))
    {
        SetPursuit(g_pGame->pAI->GetPursuit(outcomePursuit_).IsValid() ? outcomePursuit_ : nullptr, true);
        return update;
    }

    if (outcomePursuit_)
    {
        if (!outcomeHoldFinished_)
        {
            outcomeHoldFinished_ = true;
            update.outcomeHoldFinished = true;
            update.outcomeWasDispatched = outcomeDispatched_;
        }
        if (g_pGame->pSound->pSpeech->ReferencesPursuit(outcomeActivity_, outcomePursuit_))
        {
            DeactivatePursuit();
            return update;
        }
        ForgetOutcomeState();
        update.outcomeStateReleased = true;
    }
    DeactivatePursuit();
    return update;
}

native::IPursuit* PoliceRadioController::Pursuit() const
{
    return pursuit_.Load();
}

bool PoliceRadioController::IsActive() const
{
    return InterlockedCompareExchange(const_cast<volatile long*>(&active_), 0L, 0L) != 0;
}

nfs::SoundAiBustedOutcomeUpdate PoliceRadioController::DispatchPendingOutcome(
    native::IActivity* activity,
    void* actor,
    std::uint32_t now
)
{
    if (outcomePursuit_ && !outcomeActivity_ && g_pGame->pSound->pSpeech->IsSupportedActivity(activity))
    {
        outcomeActivity_ = activity;
    }
    if (!outcomePursuit_ || outcomeDispatched_ || outcomeHoldFinished_ || !DeadlinePending(outcomeHoldUntil_, now) ||
        activity != outcomeActivity_)
    {
        return {};
    }
    RestoreOutcomeVoiceContext(g_pGame->pSound->pSpeech->ResolvePrimary(activity), actor);
    auto update = g_pGame->pSound->pSpeech->DispatchAiPerpBustedOutcome(activity, actor);
    outcomeDispatched_ = update.dispatched;
    return update;
}

void PoliceRadioController::RestoreOutcomeVoiceContext(void* soundAi, void* actor) const
{
    if (!outcomePursuit_ || !g_pGame->pSound->pSpeech->IsSupportedPrimary(soundAi) || g_pGame->pSound->pSpeech->
        ResolvePrimary(outcomeActivity_) != soundAi)
    {
        return;
    }
    game::Field<std::uint32_t>(soundAi, game::layout::SoundAiFlags) |= game::layout::SoundAiFlagBusted;
    game::Field<int>(soundAi, game::layout::SoundAiFocus) = game::layout::SoundAiFocusTerminal;
    game::Field<int>(soundAi, game::layout::SoundAiPursuitState) = game::layout::SoundAiPursuitStateInactive;
    if (outcomeHoldFinished_)
    {
        return;
    }
    // The stopped offender may already be detached. Keep value snapshots,
    // rather than reading a destroyed pursuit or the patrol player's zero Heat.
    game::Field<int>(soundAi, game::layout::SoundAiHeat) = outcomeHeat_;
    game::Field<float>(soundAi, 0x140) = outcomeDuration_;
    if (g_pGame->pSound->pSpeech->IsSupportedVoiceActor(actor))
    {
        game::Field<bool>(actor, game::layout::EaxCopActive) = true;
        game::Field<bool>(actor, game::layout::EaxCopHasSight) = true;
    }
}

bool PoliceRadioController::AllowsObservationSpeech(std::uint32_t now) const
{
    return IsActive() && (!startReportActor_ || !g_pGame->pSound->pSpeech->HasPendingSpeech(startReportActor_)) && !
           startReportPending_ && !outcomePursuit_ && !targetSwitchPending_ && !DeadlinePending(
               observationSpeechAfter_,
               now
           );
}

bool PoliceRadioController::ShouldSuppressLostVisual(std::uint32_t now) const
{
    return (targetSwitchPending_ && DeadlinePending(targetSwitchDeadline_, now)) ||
           // The playback deadline is not the lifetime of the arrested outcome.
           // Synchronize releases it when SoundAI drops the old pursuit, or when
           // a new active pursuit supersedes it.
           outcomePursuit_ != nullptr;
}

PoliceRadioPromotion PoliceRadioController::PromoteAfterNativeSync(void* soundAi)
{
    PoliceRadioPromotion result{};
    result.soundAi = soundAi;
    if (!IsActive() || !g_pGame->pSound->pSpeech->IsSupportedPrimary(soundAi))
    {
        return result;
    }

    native::IPursuit* selectedPursuit = Pursuit();
    if (!g_pGame->pAI->GetPursuit(selectedPursuit).IsValid())
    {
        return result;
    }

    result.attempted = true;
    result.selectedPursuit = selectedPursuit;
    result.previousPursuit = game::Field<native::IPursuit*>(soundAi, game::layout::SoundAiPursuit);
    result.nativeAiPursuit = game::Field<void*>(soundAi, game::layout::SoundAiAiPursuit);
    result.previousState = game::Field<int>(soundAi, game::layout::SoundAiPursuitState);
    result.focus = game::Field<int>(soundAi, game::layout::SoundAiFocus);
    native::IActivity* activity = g_pGame->pSound->pSpeech->ResolveActivityFromPrimary(soundAi);
    result.voiceActorCount = g_pGame->pSound->pSpeech->VoiceActorCount(activity);
    result.selectedPursuitAlreadyAttached = g_pGame->pSound->pSpeech->IsObjectAttached(activity, selectedPursuit);
    if (!result.selectedPursuitAlreadyAttached)
    {
        // Native SoundAI retains only the first non-local pursuit in
        // mAIPursuit. If several racers are being chased, explicitly attach
        // the player's selected pursuit before exposing it to the radio flow.
        result.attachedSelectedPursuit = g_pGame->pSound->pSpeech->AttachObject(activity, selectedPursuit);
        if (!result.attachedSelectedPursuit)
        {
            return result;
        }
    }

    // SyncPursuit uses two offender slots. mPursuit drives dispatch and
    // conversation flows; mAIPursuit drives observations such as braking,
    // U-turns, loss/reacquisition and the bullhorn setup. Publishing only the
    // first slot creates a contradictory "two suspects" context and leaves
    // observations bound to the first racer encountered in the world.
    game::Field<void*>(soundAi, game::layout::SoundAiPursuit) = selectedPursuit;
    game::Field<void*>(soundAi, game::layout::SoundAiAiPursuit) = selectedPursuit;
    result.reboundNativeAiPursuit = result.nativeAiPursuit != selectedPursuit;

    if (!g_pGame->pAI->GetPursuit(selectedPursuit).IsPerpBusted() && g_pGame->pAI->GetPursuit(selectedPursuit).
                                                                              GetPursuitStatus() !=
        nfs::PursuitStatus::Busted && selectedPursuit != outcomePursuit_)
    {
        auto& state = game::Field<int>(soundAi, game::layout::SoundAiPursuitState);
        auto& focus = game::Field<int>(soundAi, game::layout::SoundAiFocus);
        auto& flags = game::Field<std::uint32_t>(soundAi, game::layout::SoundAiFlags);

        // Promote only invalid/terminal state. SoundAI legitimately advances
        // state 0 -> 1 while its observation and AnytimeEvents machines are
        // processing suspect braking, U-turns and behaviour changes. Resetting
        // it to zero after every native SyncPursuit call starves those machines
        // and suppresses their radio reports.
        bool normalized = false;
        if (state == game::layout::SoundAiPursuitStateInactive)
        {
            state = game::layout::SoundAiPursuitStateActive;
            normalized = true;
        }
        if (focus == game::layout::SoundAiFocusStrategy)
        {
            conversationEstablished_ = true;
        }
        if ((conversationEstablished_ && focus == game::layout::SoundAiFocusPursuit) || focus ==
            game::layout::SoundAiFocusLost || focus == game::layout::SoundAiFocusTerminal)
        {
            // A race-to-freeroam reset is not a new pursuit. Once native
            // SetupFlow has completed, recover the established radio phase.
            focus = conversationEstablished_ ? game::layout::SoundAiFocusStrategy : game::layout::SoundAiFocusPursuit;
            normalized = true;
        }
        if ((flags & game::layout::SoundAiFlagBusted) != 0)
        {
            flags &= ~game::layout::SoundAiFlagBusted;
            normalized = true;
        }
        result.normalizedConversationState = normalized;
    }
    result.promoted = true;

    return result;
}

void PoliceRadioController::DeactivatePursuit()
{
    InterlockedExchange(&active_, 0L);
    pursuit_.Exchange(nullptr);
    startReportPursuit_ = nullptr;
    startReportActor_ = nullptr;
    startReportPending_ = false;
    startContextPrepared_ = false;
    pursuitInCooldown_ = false;
    conversationEstablished_ = false;
    observationSpeechAfter_ = 0;
}

void PoliceRadioController::ForgetOutcomeState()
{
    // Do not clear SoundAI's terminal focus or BUSTED flag here. With no
    // replacement pursuit, returning the global state to kPursuit makes the
    // stock state machine reinterpret the completed AI pursuit as "lost".
    // PreparePursuitStartContext resets these one-shot markers atomically when
    // a real new pursuit is ready to take ownership of the radio context.
    outcomeActivity_ = nullptr;
    outcomePursuit_ = nullptr;
    outcomeHoldUntil_ = 0;
    outcomeHeat_ = 1;
    outcomeDuration_ = 0.0f;
    outcomeDispatched_ = false;
    outcomeHoldFinished_ = false;
}

void PoliceRadioController::ForgetTargetSwitch()
{
    targetSwitchSourcePursuit_ = nullptr;
    targetSwitchDeadline_ = 0;
    targetSwitchPending_ = false;
}

void PoliceRadioController::ForgetRoadblockReport()
{
    pendingRoadblockPursuit_ = nullptr;
    pendingRoadblockUntil_ = 0;
}

void PoliceRadioController::QueuePursuitStartReport(native::IPursuit* pursuit, void* voiceActor)
{
    startReportPursuit_ = pursuit;
    startReportActor_ = voiceActor;
    conversationEstablished_ = false;
    startReportPending_ = pursuit != nullptr;
    startContextPrepared_ = false;
}
} // namespace cpa
