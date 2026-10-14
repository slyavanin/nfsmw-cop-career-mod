#pragma once
#include "platform/mw05/types.hpp"

#include "audio/speech/speech_objects.hpp"

#include "audio/speech/sound_ai_enums.hpp"
#include "audio/speech/police_speech_events.hpp"

#include <cstddef>
#include <cstdint>

namespace cpa::nfs
{
struct SoundAiVoiceActorUpdate
{
    bool attempted = false;
    bool succeeded = false;
    int actorsBefore = -1;
    int actorsAfter = -1;
    std::uint32_t actorId = 0;
    native::EAXCop* actor = nullptr;
};

struct SoundAiBustedOutcomeUpdate
{
    bool inspected = false;
    bool actorRegistered = false;
    bool methodSupported = false;
    bool attempted = false;
    bool dispatched = false;
    int previousState = -1;
    int previousFocus = -1;
    int voiceActorCount = -1;
};

struct SoundAiPursuitStartReportUpdate
{
    bool attempted = false;
    bool dispatched = false;
    native::EAXCop* actor = nullptr;
    bool leaderAttempted = false;
    bool leaderAccepted = false;
    bool dispatcherAvailable = false;
    bool setupAttempted = false;
    native::SetupFlow* setupFlow = nullptr;
    native::SpeechDispatcher* dispatcher = nullptr;
    int setupStageBefore = -1;
    int setupStageAfter = -1;
    int actorStateBefore = -1;
    int actorStateAfter = -1;
    int pursuitState = -1;
    int focus = -1;
    int voiceActorCount = -1;
};

struct SoundAiPursuitContextUpdate
{
    bool prepared = false;
    int previousFocus = -1;
    int focus = -1;
    std::uint32_t previousFlags = 0;
    std::uint32_t flags = 0;
};

struct SoundAiCooldownRecoveryUpdate
{
    bool pursuitReferenced = false;
    bool restored = false;
    int previousFocus = -1;
    int focus = -1;
};

struct SoundAiVisualContactUpdate
{
    bool attempted = false;
    bool invoked = false;
    bool pursuitContextMatched = false;
    native::EAXCop* actor = nullptr;
    int focus = -1;
    int voiceActorCount = -1;
};

struct SoundAiRoadblockUpdate
{
    int focus = -1;
    const char* waitReason = "context-not-ready";
    bool attempted = false;
    bool invoked = false;
    bool pursuitContextMatched = false;
    bool requestAccepted = false;
    bool replyAccepted = false;
    native::RoadblockFlow* flow = nullptr;
    std::uint32_t flagsBefore = 0;
    std::uint32_t flagsAfter = 0;
};

// Stable snapshot of the native police speech controller. These are the
// fields that select which pursuit, voice actor and conversation flow own the
// radio at the instant of the read.
struct SoundAiRuntimeState
{
    bool readable = false;
    native::SoundAI* primary = nullptr;
    native::IActivity* activity = nullptr;
    native::SpeechDispatcher* dispatcher = nullptr;
    native::EAXCop* leader = nullptr;
    native::EAXCop* latestCop = nullptr;
    native::IPursuit* pursuit = nullptr;
    native::IPursuit* aiPursuit = nullptr;
    native::StrategyFlow* strategyFlow = nullptr;
    native::RoadblockFlow* roadblockFlow = nullptr;
    std::uint32_t flags = 0;
    int focus = -1;
    int pursuitState = -1;
    int voiceActorCount = -1;
    int strategyStage = -1;
    std::uint32_t roadblockFlags = 0;
    float nearestCopDistance = -1.0f;
    int copObservationCount = -1;
    float speedMph = -1.0f;
};

struct SoundAiBullhornUpdate
{
    bool attempted = false;
    bool invoked = false;
    bool pursuitContextMatched = false;
    bool leaderAttempted = false;
    bool leaderAccepted = false;
    bool setupInvoked = false;
    native::EAXCop* actor = nullptr;
    int actorState = -1;
    int voiceActorCount = -1;
};

struct SoundAiSuspectManeuverUpdate
{
    EPoliceSuspectManeuver maneuver = EPoliceSuspectManeuver::Behaviour;
    bool attempted = false;
    bool invoked = false;
    bool pursuitContextMatched = false;
    native::EAXCop* actor = nullptr;
    int focus = -1;
    int voiceActorCount = -1;
};

// Narrow adapter over the native Speech::SoundAI owned by AICopManager.
// Voice actors and radio context are sound-only state: they never add
// PlayerCar to AICopManager's AI-owned vehicle roster.
class SoundAiFacade
{
public:
    native::IActivity* ResolveActivity(native::AICopManager* copManager) const;
    native::IActivity* ResolveActivityFromPrimary(native::SoundAI* soundAi) const;
    native::SoundAI* ResolvePrimary(native::IActivity* activity) const;
    bool IsSupportedActivity(native::IActivity* activity) const;
    bool IsSupportedPrimary(native::SoundAI* soundAi) const;
    bool IsSupportedVoiceActor(native::EAXCop* actor) const;
    // Refresh the selected offender and PlayerCar perception after stock
    // SoundAI has sampled LocalPlayer and its concrete AI-cop roster.
    bool SynchronizePlayerContext(
        native::IActivity* activity,
        native::EAXCop* actor,
        native::IPursuit* pursuit,
        native::IVehicle* playerVehicle,
        bool hasSight
    ) const;

    // EAXCop has exactly 130 virtual methods in this executable. The bounded
    // resolver exposes every recovered slot without allowing callers to walk
    // into the adjacent ReqHeliJoin string/table at vtable +0x208.
    std::uintptr_t GetVoiceMethodAddress(native::EAXCop* actor, std::size_t slot) const;
    SoundAiRuntimeState ReadRuntimeState(native::IActivity* activity) const;

    bool IsObjectAttached(native::IActivity* activity, native::SimInterface* object) const;
    bool AttachObject(native::IActivity* activity, native::SimInterface* object) const;
    bool DetachObject(native::IActivity* activity, native::SimInterface* object) const;

    int GetVoiceActorCount(native::IActivity* activity) const;
    bool HasVoiceActor(
        native::IActivity* activity,
        std::uint32_t actorId,
        native::EAXCop* expectedActor = nullptr
    ) const;
    SoundAiVoiceActorUpdate AddPoliceVoiceActor(native::IActivity* activity, native::IVehicle* vehicle) const;
    bool SynchronizeVehicleVoice(native::IActivity* activity, native::EAXCop* actor, native::IVehicle* vehicle) const;
    bool HasLostVisualReport(native::EAXCop* actor) const;
    bool HasPendingSpeech(native::EAXCop* actor, std::uintptr_t eventDescriptor = 0) const;
    bool RemovePoliceVoiceActor(native::IActivity* activity, std::uint32_t actorId) const;
    SoundAiPursuitStartReportUpdate DispatchPursuitStartReport(
        native::IActivity* activity,
        native::EAXCop* actor,
        native::IPursuit* pursuit
    ) const;
    bool DispatchPoliceTactic(
        native::IActivity* activity,
        native::EAXCop* actor,
        native::IPursuit* pursuit,
        bool executing
    ) const;
    SpeechDelivery DispatchPoliceReport(
        native::IActivity* activity,
        native::EAXCop* actor,
        native::IPursuit* pursuit,
        PoliceSpeechEvent event,
        std::uint32_t argument = 0,
        std::uint32_t secondArgument = 0
    ) const;
    bool HasPoliceReport(native::EAXCop* actor, PoliceSpeechEvent event) const;
    bool HasRoadblockReply(native::IActivity* activity) const;
    bool DispatchLocationReport(native::IActivity* activity, native::EAXCop* actor, native::IPursuit* pursuit) const;
    SoundAiBullhornUpdate DispatchBullhorn(
        native::IActivity* activity,
        native::EAXCop* actor,
        native::IPursuit* pursuit
    ) const;
    SoundAiSuspectManeuverUpdate DispatchSuspectManeuver(
        native::IActivity* activity,
        native::EAXCop* actor,
        native::IPursuit* pursuit,
        EPoliceSuspectManeuver maneuver
    ) const;
    SoundAiPursuitContextUpdate PreparePursuitStartContext(
        native::IActivity* activity,
        native::IPursuit* pursuit
    ) const;
    SoundAiCooldownRecoveryUpdate RestorePursuitAfterCooldown(
        native::IActivity* activity,
        native::IPursuit* pursuit
    ) const;
    SoundAiVisualContactUpdate DispatchRegainVisual(
        native::IActivity* activity,
        native::EAXCop* actor,
        native::IPursuit* pursuit
    ) const;
    SoundAiBustedOutcomeUpdate DispatchAiPerpBustedOutcome(native::IActivity* activity, native::EAXCop* actor) const;
    SoundAiRoadblockUpdate DispatchRoadblockReport(
        native::IActivity* activity, native::EAXCop* actor, native::IPursuit* pursuit,
        bool requestAccepted, bool replyAccepted, bool deployed, bool managerAccepted) const;
    bool ReferencesPursuit(native::IActivity* activity, native::IPursuit* pursuit) const;

private:
    using VoiceActorPair = SoundAIView::VoiceActorPair;

    static bool IsUsableInterface(native::IVehicle* object);
    bool ReadVoiceActors(native::IActivity* activity, VoiceActorPair** begin, VoiceActorPair** end) const;
    static bool IsCurrentPrimary(const native::SoundAI* soundAi);
    bool ContainsVoiceActor(native::IActivity* activity, const native::EAXCop* actor) const;
    static bool HasActivePursuitContext(native::SoundAI* soundAi, native::IPursuit* pursuit, int focus);
    static bool IsActivePursuitFocus(int focus);
};
} // namespace cpa::nfs
