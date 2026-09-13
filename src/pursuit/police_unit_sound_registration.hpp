#pragma once

#include "nfs/mw05/types.hpp"

#include "nfs/sound_ai.hpp"

namespace cpa
{
struct SoundAiRegistrationUpdate
{
    native::IActivity* previousActivity = nullptr;
    native::IVehicle* previousVehicle = nullptr;
    native::IActivity* activity = nullptr;
    native::IVehicle* vehicle = nullptr;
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
        native::AICopManager* copManager,
        native::IVehicle* playerVehicle,
        native::ISimable* playerSimable,
        bool shouldRegister
    );

    bool IsRegistered() const;
    bool IsRegisteredFor(native::IActivity* activity, native::IVehicle* vehicle, native::ISimable* simable) const;
    native::IActivity* Activity() const;
    native::IVehicle* Vehicle() const;
    native::ISimable* Simable() const;
    void* VoiceActor() const;
    native::IActivity* ResolveActivity(native::AICopManager* copManager) const;

private:
    nfs::SoundAiFacade soundAi_{};
    native::IActivity* activity_ = nullptr;
    native::IVehicle* vehicle_ = nullptr;
    native::ISimable* simable_ = nullptr;
    std::uint32_t voiceActorId_ = 0;
    void* voiceActor_ = nullptr;
    bool ownsActivityAttachment_ = false;
};
} // namespace cpa
