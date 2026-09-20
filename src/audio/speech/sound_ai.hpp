#pragma once

#include "platform/mw05/types.hpp"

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
    void* actor = nullptr;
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
    void* actor = nullptr;
    bool leaderAttempted = false;
    bool leaderAccepted = false;
    bool dispatcherAvailable = false;
    bool setupAttempted = false;
    void* setupFlow = nullptr;
    void* dispatcher = nullptr;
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
    void* actor = nullptr;
    int focus = -1;
    int voiceActorCount = -1;
};

struct SoundAiRoadblockUpdate
{
    bool attempted = false;
    bool invoked = false;
    bool pursuitContextMatched = false;
    void* flow = nullptr;
    std::uint32_t flagsBefore = 0;
    std::uint32_t flagsAfter = 0;
};

// Stable snapshot of the native police speech controller. These are the
// fields that select which pursuit, voice actor and conversation flow own the
// radio at the instant of the read.
struct SoundAiRuntimeState
{
    bool readable = false;
    void* primary = nullptr;
    native::IActivity* activity = nullptr;
    void* dispatcher = nullptr;
    void* leader = nullptr;
    void* latestCop = nullptr;
    native::IPursuit* pursuit = nullptr;
    void* aiPursuit = nullptr;
    void* strategyFlow = nullptr;
    void* roadblockFlow = nullptr;
    std::uint32_t flags = 0;
    int focus = -1;
    int pursuitState = -1;
    int voiceActorCount = -1;
    int strategyStage = -1;
    std::uint32_t roadblockFlags = 0;
};

struct SoundAiBullhornUpdate
{
    bool attempted = false;
    bool invoked = false;
    bool pursuitContextMatched = false;
    bool leaderAttempted = false;
    bool leaderAccepted = false;
    bool setupInvoked = false;
    void* actor = nullptr;
    int actorState = -1;
    int voiceActorCount = -1;
};

struct SoundAiSuspectManeuverUpdate
{
    EPoliceSuspectManeuver maneuver = EPoliceSuspectManeuver::Behaviour;
    bool attempted = false;
    bool invoked = false;
    bool pursuitContextMatched = false;
    void* actor = nullptr;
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
    native::IActivity* ResolveActivityFromPrimary(void* soundAi) const;
    void* ResolvePrimary(native::IActivity* activity) const;
    bool IsSupportedActivity(native::IActivity* activity) const;
    bool IsSupportedPrimary(void* soundAi) const;
    bool IsSupportedVoiceActor(void* actor) const;
    // Refresh the selected offender and PlayerCar perception after stock
    // SoundAI has sampled LocalPlayer and its concrete AI-cop roster.
    bool SynchronizePlayerContext(
        native::IActivity* activity,
        void* actor,
        native::IPursuit* pursuit,
        native::IVehicle* playerVehicle,
        bool hasSight
    ) const;

    // EAXCop has exactly 130 virtual methods in this executable. The bounded
    // resolver exposes every recovered slot without allowing callers to walk
    // into the adjacent ReqHeliJoin string/table at vtable +0x208.
    std::uintptr_t GetVoiceMethodAddress(void* actor, std::size_t slot) const;
    SoundAiRuntimeState ReadRuntimeState(native::IActivity* activity) const;

    bool IsObjectAttached(native::IActivity* activity, void* object) const;
    bool AttachObject(native::IActivity* activity, void* object) const;
    bool DetachObject(native::IActivity* activity, void* object) const;

    int VoiceActorCount(native::IActivity* activity) const;
    bool HasVoiceActor(native::IActivity* activity, std::uint32_t actorId, void* expectedActor = nullptr) const;
    SoundAiVoiceActorUpdate AddPoliceVoiceActor(native::IActivity* activity, native::IVehicle* vehicle) const;
    bool SynchronizeVehicleVoice(native::IActivity* activity, void* actor, native::IVehicle* vehicle) const;
    bool HasLostVisualReport(void* actor) const;
    bool HasPendingSpeech(void* actor, std::uintptr_t eventDescriptor = 0) const;
    bool RemovePoliceVoiceActor(native::IActivity* activity, std::uint32_t actorId) const;
    SoundAiPursuitStartReportUpdate DispatchPursuitStartReport(
        native::IActivity* activity,
        void* actor,
        native::IPursuit* pursuit
    ) const;
    bool DispatchPoliceTactic(
        native::IActivity* activity,
        void* actor,
        native::IPursuit* pursuit,
        bool executing
    ) const;
    SpeechDelivery DispatchPoliceReport(
        native::IActivity* activity,
        void* actor,
        native::IPursuit* pursuit,
        PoliceSpeechEvent event,
        std::uint32_t argument = 0,
        std::uint32_t secondArgument = 0
    ) const;
    bool HasPoliceReport(void* actor, PoliceSpeechEvent event) const;
    bool DispatchLocationReport(native::IActivity* activity, void* actor, native::IPursuit* pursuit) const;
    SoundAiBullhornUpdate DispatchBullhorn(native::IActivity* activity, void* actor, native::IPursuit* pursuit) const;
    SoundAiSuspectManeuverUpdate DispatchSuspectManeuver(
        native::IActivity* activity,
        void* actor,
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
        void* actor,
        native::IPursuit* pursuit
    ) const;
    SoundAiBustedOutcomeUpdate DispatchAiPerpBustedOutcome(native::IActivity* activity, void* actor) const;
    SoundAiRoadblockUpdate DispatchRoadblockReport(native::IActivity* activity, native::IPursuit* pursuit) const;
    bool ReferencesPursuit(native::IActivity* activity, native::IPursuit* pursuit) const;

private:
    struct VoiceActorPair
    {
        std::uint32_t unitId;
        void* actor;
    };

    static bool IsUsableInterface(void* object);
    bool ReadVoiceActors(native::IActivity* activity, VoiceActorPair** begin, VoiceActorPair** end) const;
    static bool IsCurrentPrimary(const void* soundAi);
    bool ContainsVoiceActor(native::IActivity* activity, const void* actor) const;
    static bool HasActivePursuitContext(void* soundAi, native::IPursuit* pursuit, int focus);
    static bool IsActivePursuitFocus(int focus);
};
} // namespace cpa::nfs
