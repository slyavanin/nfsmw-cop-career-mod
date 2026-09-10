#pragma once

#include <cstddef>
#include <cstdint>

namespace cpa::nfs {

struct SoundAiVoiceActorUpdate {
    bool attempted = false;
    bool succeeded = false;
    int actorsBefore = -1;
    int actorsAfter = -1;
    std::uint32_t actorId = 0;
    void* actor = nullptr;
};

struct SoundAiBustedOutcomeUpdate {
    bool attempted = false;
    bool dispatched = false;
    int previousState = -1;
    int previousFocus = -1;
    int voiceActorCount = -1;
};

struct SoundAiPursuitStartReportUpdate {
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

struct SoundAiPursuitContextUpdate {
    bool prepared = false;
    int previousFocus = -1;
    int focus = -1;
    std::uint32_t previousFlags = 0;
    std::uint32_t flags = 0;
};

struct SoundAiCooldownRecoveryUpdate {
    bool pursuitReferenced = false;
    bool restored = false;
    int previousFocus = -1;
    int focus = -1;
};

struct SoundAiVisualContactUpdate {
    bool attempted = false;
    bool invoked = false;
    bool pursuitContextMatched = false;
    void* actor = nullptr;
    int focus = -1;
    int voiceActorCount = -1;
};

struct SoundAiRoadblockUpdate {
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
struct SoundAiRuntimeState {
    bool readable = false;
    void* primary = nullptr;
    void* activity = nullptr;
    void* dispatcher = nullptr;
    void* leader = nullptr;
    void* latestCop = nullptr;
    void* pursuit = nullptr;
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

struct SoundAiBullhornUpdate {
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

enum class EPoliceSuspectManeuver {
    Brake,
    Behaviour,
    UTurn,
};

struct SoundAiSuspectManeuverUpdate {
    EPoliceSuspectManeuver maneuver =
        EPoliceSuspectManeuver::Behaviour;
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
class SoundAiFacade {
public:
    void* ResolveActivity(void* copManager) const;
    void* ResolvePrimary(void* activity) const;
    bool IsSupportedActivity(void* activity) const;
    bool IsSupportedPrimary(void* soundAi) const;
    bool IsSupportedVoiceActor(void* actor) const;
    // Refresh the selected offender and PlayerCar perception after stock
    // SoundAI has sampled LocalPlayer and its concrete AI-cop roster.
    bool SynchronizePlayerContext(
        void* activity, void* actor, void* pursuit,
        void* playerVehicle, bool hasSight) const;

    // EAXCop has exactly 130 virtual methods in this executable. The bounded
    // resolver exposes every recovered slot without allowing callers to walk
    // into the adjacent ReqHeliJoin string/table at vtable +0x208.
    std::uintptr_t GetVoiceMethodAddress(
        void* actor, std::size_t slot) const;
    SoundAiRuntimeState ReadRuntimeState(
        void* activity) const;

    bool IsObjectAttached(
        void* activity, void* object) const;
    bool AttachObject(void* activity, void* object) const;
    bool DetachObject(void* activity, void* object) const;

    int VoiceActorCount(void* activity) const;
    bool HasVoiceActor(
        void* activity, std::uint32_t actorId,
        void* expectedActor = nullptr) const;
    SoundAiVoiceActorUpdate AddPoliceVoiceActor(
        void* activity, void* vehicle) const;
    bool RemovePoliceVoiceActor(
        void* activity, std::uint32_t actorId) const;
    SoundAiPursuitStartReportUpdate
    DispatchPursuitStartReport(
        void* activity, void* actor,
        void* pursuit) const;
    SoundAiBullhornUpdate DispatchBullhorn(
        void* activity, void* actor,
        void* pursuit) const;
    SoundAiSuspectManeuverUpdate
    DispatchSuspectManeuver(
        void* activity, void* actor,
        void* pursuit,
        EPoliceSuspectManeuver maneuver) const;
    SoundAiPursuitContextUpdate PreparePursuitStartContext(
        void* activity, void* pursuit) const;
    SoundAiCooldownRecoveryUpdate RestorePursuitAfterCooldown(
        void* activity, void* pursuit) const;
    SoundAiVisualContactUpdate DispatchRegainVisual(
        void* activity, void* actor,
        void* pursuit) const;
    SoundAiBustedOutcomeUpdate DispatchAiPerpBustedOutcome(
        void* activity, void* actor) const;
    SoundAiRoadblockUpdate DispatchRoadblockReport(
        void* activity, void* pursuit) const;
    bool ReferencesPursuit(
        void* activity, void* pursuit) const;

private:
    struct VoiceActorPair {
        std::uint32_t unitId;
        void* actor;
    };

    static bool IsUsableInterface(void* object);
    bool ReadVoiceActors(
        void* activity, VoiceActorPair** begin,
        VoiceActorPair** end) const;
    static bool IsSupportedNativeFunction(
        std::uintptr_t preferredAddress,
        const std::uint8_t* expected,
        std::size_t expectedSize);
    static bool IsActivePursuitFocus(int focus);
};

}  // namespace cpa::nfs
