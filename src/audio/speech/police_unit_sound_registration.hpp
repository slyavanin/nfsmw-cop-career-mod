#pragma once
#include "platform/sdk.hpp"


#include <NFSMODSDK/Game.MW05/Audio/SoundAI.h>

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
    native::EAXCop* voiceActor = nullptr;
    bool staleRegistrationForgotten = false;
    bool activityUnavailable = false;
};

// Maintains PlayerCar's voice-actor lifetime independently from both
// AICopManager's AI-owned vehicle roster and AIPursuit membership.
class PoliceUnitSoundRegistration final
{
public:
    explicit PoliceUnitSoundRegistration(const nfs::SoundAiFacade& speech) :
        m_speech(speech)
    {
    }

    PoliceUnitSoundRegistration(const PoliceUnitSoundRegistration&) = delete;
    PoliceUnitSoundRegistration& operator=(const PoliceUnitSoundRegistration&) = delete;
    SoundAiRegistrationUpdate Synchronize(
        native::AICopManager* copManager,
        native::IVehicle* playerVehicle,
        native::ISimable* playerSimable,
        bool shouldRegister
    );

    bool IsRegistered() const;
    bool IsRegisteredFor(native::IActivity* activity, native::IVehicle* vehicle, native::ISimable* simable) const;
    native::IActivity* GetActivity() const;
    native::IVehicle* GetVehicle() const;
    native::ISimable* GetSimable() const;
    native::EAXCop* GetVoiceActor() const;
    native::IActivity* ResolveActivity(native::AICopManager* copManager) const;

private:
    const nfs::SoundAiFacade& m_speech;
    native::IActivity* activity_ = nullptr;
    native::IVehicle* vehicle_ = nullptr;
    native::ISimable* simable_ = nullptr;
    std::uint32_t voiceActorId_ = 0;
    native::EAXCop* voiceActor_ = nullptr;
    bool ownsActivityAttachment_ = false;
};
} // namespace cpa
