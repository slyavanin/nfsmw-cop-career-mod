#pragma once

#include "nfs/sound_ai.hpp"

namespace cpa
{
struct SoundAiRegistrationUpdate
{
    void* previousActivity = nullptr;
    void* previousVehicle = nullptr;
    void* activity = nullptr;
    void* vehicle = nullptr;
    bool detachAttempted = false;
    bool detachSucceeded = false;
    bool voiceActorRemoveAttempted = false;
    bool voiceActorRemoveSucceeded = false;
    bool attachAttempted = false;
    bool attachSucceeded = false;
    bool activityAttachSucceeded = false;
    bool activityAlreadyAttached = false;
    bool voiceActorAddAttempted = false;
    bool voiceActorAddSucceeded = false;
    int voiceActorsBefore = -1;
    int voiceActorsAfter = -1;
    std::uint32_t voiceActorId = 0;
    void* voiceActor = nullptr;
    bool staleRegistrationForgotten = false;
    bool activityUnavailable = false;
};

// Maintains PlayerCar's voice-actor lifetime independently from both
// AICopManager's AI-owned vehicle roster and AIPursuit membership.
class PoliceUnitSoundRegistration
{
public:
    SoundAiRegistrationUpdate Synchronize(
        void* copManager,
        void* playerVehicle,
        void* playerSimable,
        bool shouldRegister
    );

    bool IsRegistered() const;
    bool IsRegisteredFor(void* activity, void* vehicle, void* simable) const;
    void* Activity() const;
    void* Vehicle() const;
    void* Simable() const;
    void* VoiceActor() const;
    void* ResolveActivity(void* copManager) const;

private:
    nfs::SoundAiFacade soundAi_{};
    void* activity_ = nullptr;
    void* vehicle_ = nullptr;
    void* simable_ = nullptr;
    std::uint32_t voiceActorId_ = 0;
    void* voiceActor_ = nullptr;
    bool ownsActivityAttachment_ = false;
};
} // namespace cpa
