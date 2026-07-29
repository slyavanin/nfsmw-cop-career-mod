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
    bool strategyAttempted = false;
    void* strategyFlow = nullptr;
    void* dispatcher = nullptr;
    int strategyStageBefore = -1;
    int strategyStageAfter = -1;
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

struct SoundAiBullhornUpdate {
    bool attempted = false;
    bool invoked = false;
    bool pursuitContextMatched = false;
    bool leaderAttempted = false;
    bool leaderAccepted = false;
    void* actor = nullptr;
    void* event = nullptr;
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
    void* event = nullptr;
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
        void* activity) const;
    SoundAiCooldownRecoveryUpdate RestorePursuitAfterCooldown(
        void* activity, void* pursuit) const;
    SoundAiBustedOutcomeUpdate DispatchAiPerpBustedOutcome(
        void* activity) const;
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
