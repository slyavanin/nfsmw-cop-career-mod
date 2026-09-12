#pragma once

#include <cstdint>

#include "nfs/sound_ai.hpp"

namespace cpa
{
struct PoliceRadioPromotion
{
    void* soundAi = nullptr;
    void* previousPursuit = nullptr;
    void* nativeAiPursuit = nullptr;
    void* selectedPursuit = nullptr;
    int previousState = -1;
    int focus = -1;
    int voiceActorCount = -1;
    bool attempted = false;
    bool selectedPursuitAlreadyAttached = false;
    bool attachedSelectedPursuit = false;
    bool reboundNativeAiPursuit = false;
    bool normalizedConversationState = false;
    bool promoted = false;
};

struct PoliceRadioStateUpdate
{
    bool targetSwitchCompleted = false;
    bool targetSwitchReacquired = false;
    bool targetSwitchExpired = false;
    bool targetReacquired = false;
    bool outcomeHoldStarted = false;
    bool outcomeHoldFinished = false;
    bool outcomeWasDispatched = false;
    bool outcomeStateReleased = false;
    nfs::SoundAiCooldownRecoveryUpdate cooldownRecovery{};
    nfs::SoundAiPursuitContextUpdate startContext{};
    nfs::SoundAiPursuitStartReportUpdate startReport{};
    nfs::SoundAiBustedOutcomeUpdate bustedOutcome{};
    nfs::SoundAiRoadblockUpdate roadblock{};
};

// Bridges the player's AI-racer pursuit into the stock police speech state
// machine. SoundAI normally keeps AI-racer pursuits only in mAIPursuit and
// drives dispatch/conversation exclusively from mPursuit (the local offender
// slot). This controller promotes only the pursuit selected by CopPlayerAlly,
// immediately after native SyncPursuit has completed.
class PoliceRadioController
{
public:
    void SetPursuit(void* pursuit, bool active);
    void BeginTargetSwitch(void* currentPursuit, std::uint32_t now);
    void QueueRoadblockReport(void* pursuit, std::uint32_t now);
    void Clear();
    PoliceRadioStateUpdate Synchronize(
        void* soundAiActivity,
        void* voiceActor,
        void* pursuit,
        bool pursuitActive,
        bool pursuitInCooldown,
        bool offenderBusted,
        std::uint32_t now
    );

    void* Pursuit() const;
    bool IsActive() const;
    nfs::SoundAiBustedOutcomeUpdate DispatchPendingOutcome(void* activity, void* actor, std::uint32_t now);
    void RestoreOutcomeVoiceContext(void* soundAi, void* actor) const;
    bool AllowsObservationSpeech(std::uint32_t now) const;
    bool ShouldSuppressLostVisual(std::uint32_t now) const;

    PoliceRadioPromotion PromoteAfterNativeSync(void* soundAi);

private:
    nfs::SoundAiFacade soundAi_{};
    void* volatile pursuit_ = nullptr;
    volatile long active_ = 0;
    void* outcomeActivity_ = nullptr;
    void* outcomePursuit_ = nullptr;
    std::uint32_t outcomeHoldUntil_ = 0;
    bool outcomeDispatched_ = false;
    int outcomeHeat_ = 1;
    float outcomeDuration_ = 0.0f;
    bool outcomeHoldFinished_ = false;
    void* startReportPursuit_ = nullptr;
    void* startReportActor_ = nullptr;
    bool startReportPending_ = false;
    std::uint32_t observationSpeechAfter_ = 0;
    bool startContextPrepared_ = false;
    bool pursuitInCooldown_ = false;
    bool conversationEstablished_ = false;
    void* targetSwitchSourcePursuit_ = nullptr;
    std::uint32_t targetSwitchDeadline_ = 0;
    bool targetSwitchPending_ = false;
    void* pendingRoadblockPursuit_ = nullptr;
    std::uint32_t pendingRoadblockUntil_ = 0;
    void* lastRoadblockPursuit_ = nullptr;
    std::uint32_t lastRoadblockReportAt_ = 0;

    void DeactivatePursuit();
    void ForgetOutcomeState();
    void ForgetTargetSwitch();
    void ForgetRoadblockReport();
    void QueuePursuitStartReport(void* pursuit, void* voiceActor);
};
} // namespace cpa
