#pragma once
#include "platform/sdk.hpp"

#include "platform/atomic_pointer.hpp"


#include <cstdint>

#include <NFSMODSDK/Game.MW05/Audio/SoundAI.h>
#include "audio/speech/police_report_queue.hpp"
#include "world/world_vehicle_ref.hpp"

namespace cpa
{
struct PoliceRadioPromotion
{
    native::SoundAI* soundAi = nullptr;
    native::IPursuit* previousPursuit = nullptr;
    native::IPursuit* nativeAiPursuit = nullptr;
    native::IPursuit* selectedPursuit = nullptr;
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
class PoliceRadioController final
{
public:
    explicit PoliceRadioController(const nfs::SoundAiFacade& speech) :
        m_speech(speech)
    {
    }

    PoliceRadioController(const PoliceRadioController&) = delete;
    PoliceRadioController& operator=(const PoliceRadioController&) = delete;
    void SetPursuit(native::IPursuit* pursuit, bool active);
    void BeginTargetSwitch(native::IPursuit* currentPursuit, std::uint32_t now);
    void QueueRoadblockReport(native::IPursuit* pursuit, std::uint32_t now);
    void QueueRoadblockRequest(native::IPursuit* pursuit, WorldVehicleRef target,
        std::uint64_t operation, int deployed, std::uint32_t now);
    void CancelRoadblockRequest(native::IPursuit* pursuit, WorldVehicleRef target, std::uint64_t operation);
    void ObserveRoadblockReply(native::SpeechDispatcher* dispatcher, native::EAXCop* actor);
    bool ShouldSuppressRoadblockRequest(native::EAXCop* actor) const;
    bool ShouldSuppressRoadblockReply(native::EAXCop* actor) const;
    bool DispatchPoliceTactic(native::IActivity* activity, native::EAXCop* actor, std::uint32_t now);
    void QueueVehicleReport(native::IActivity* activity, std::uint32_t now);
    void QueueReport(
        nfs::PoliceSpeechEvent event,
        native::IPursuit* pursuit,
        std::uint32_t now,
        std::uint32_t argument = 0,
        std::uint32_t secondArgument = 0
    );
    void ObserveNativeReport(
        nfs::PoliceSpeechEvent event,
        native::EAXCop* actor,
        std::uint32_t argument,
        std::uint32_t secondArgument
    );
    void SynchronizeReports(native::IActivity* activity, native::EAXCop* actor, std::uint32_t now, bool hasSight);
    void InstallNativeReportObservers();
    void Clear();
    PoliceRadioStateUpdate Synchronize(
        native::IActivity* soundAiActivity,
        native::EAXCop* voiceActor,
        native::IPursuit* pursuit,
        bool pursuitActive,
        bool pursuitInCooldown,
        bool offenderBusted,
        std::uint32_t now
    );

    native::IPursuit* GetContextPursuit() const;
    bool IsActive() const;
    nfs::SoundAiBustedOutcomeUpdate DispatchPendingOutcome(
        native::IActivity* activity,
        native::EAXCop* actor,
        std::uint32_t now
    );
    void RestoreOutcomeVoiceContext(native::SoundAI* soundAi, native::EAXCop* actor) const;
    bool AllowsObservationSpeech(std::uint32_t now) const;
    bool ShouldSuppressLostVisual(std::uint32_t now) const;

    PoliceRadioPromotion PromoteAfterNativeSync(native::SoundAI* soundAi);

private:
    void InstallRolloverObservationHook();
    void ResetReports();
    bool BindReportIdentity(native::IActivity* activity);
    PoliceReportQueue reports_;
    WorldVehicleRef reportTarget_;
    native::IPursuit* reportPursuit_ = nullptr;
    native::IActivity* reportActivity_ = nullptr;
    std::uint32_t nextReportAt_ = 0;
    bool descriptionUnavailable_ = false;
    bool playerWasDestroyed_ = false;
    int reportFormation_ = -1;
    int reportDirection_ = 0;
    int candidateDirection_ = 0;
    std::uint32_t directionChangedAt_ = 0;
    std::uint32_t nextDirectionAt_ = 0;
    const nfs::SoundAiFacade& m_speech;
    AtomicPointer<native::IPursuit> pursuit_;
    volatile long active_ = 0;
    native::IActivity* outcomeActivity_ = nullptr;
    native::IPursuit* outcomePursuit_ = nullptr;
    std::uint32_t outcomeHoldUntil_ = 0;
    bool outcomeDispatched_ = false;
    std::uint32_t outcomeNextAttempt_ = 0;
    int outcomeHeat_ = 1;
    float outcomeDuration_ = 0.0f;
    bool outcomeHoldFinished_ = false;
    native::IPursuit* startReportPursuit_ = nullptr;
    native::EAXCop* startReportActor_ = nullptr;
    bool startReportPending_ = false;
    std::uint32_t observationSpeechAfter_ = 0;
    bool startContextPrepared_ = false;
    std::uint32_t describedVehicleHandle_ = 0;
    native::IPursuit* tacticPursuit_ = nullptr;
    int tacticFormation_ = 0;
    bool tacticAnnounced_ = false;
    bool tacticExecutionAnnounced_ = false;
    bool tacticWasExecuting_ = false;
    std::uint32_t nextTacticAttempt_ = 0;
    bool pursuitInCooldown_ = false;
    bool conversationEstablished_ = false;
    native::IPursuit* targetSwitchSourcePursuit_ = nullptr;
    std::uint32_t targetSwitchDeadline_ = 0;
    bool targetSwitchPending_ = false;
    struct RoadblockConversation
    {
        std::uintptr_t pursuit = 0; // Identity only; resolve from the current operation.
        WorldVehicleRef target{};
        std::uint64_t operation = 0;
        std::uint32_t deadline = 0, retryAt = 0;
        int baselineDeployed = 0;
        bool deployed = false;
        bool managerAccepted = false;
        bool requestAccepted = false, replyAccepted = false;
        bool finished = false;
        const char* lastWaitReason = nullptr; // Static diagnostic text only.
        int lastFocus = -1;
    } roadblock_;

    void DeactivatePursuit();
    void ForgetOutcomeState();
    void ForgetTargetSwitch();
    void ForgetRoadblockReport();
    bool IsCurrentRoadblockRequest() const;
    void QueuePursuitStartReport(native::IPursuit* pursuit, native::EAXCop* voiceActor);
};
} // namespace cpa
