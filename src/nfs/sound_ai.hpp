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

// Narrow adapter over the native Speech::SoundAI owned by AICopManager.
// Voice actors and radio context are sound-only state: they never add
// PlayerCar to AICopManager's AI-owned vehicle roster.
class SoundAiFacade {
public:
    void* ResolveActivity(void* copManager) const;
    void* ResolvePrimary(void* activity) const;
    bool IsSupportedActivity(void* activity) const;
    bool IsSupportedPrimary(void* soundAi) const;

    bool AttachObject(void* activity, void* object) const;
    bool DetachObject(void* activity, void* object) const;

    int VoiceActorCount(void* activity) const;
    bool HasVoiceActor(
        void* activity, std::uint32_t actorId) const;
    SoundAiVoiceActorUpdate AddPoliceVoiceActor(
        void* activity, void* vehicle) const;
    bool RemovePoliceVoiceActor(
        void* activity, std::uint32_t actorId) const;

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
};

}  // namespace cpa::nfs
