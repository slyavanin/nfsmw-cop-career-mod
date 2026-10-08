#include "platform/mw05/types.hpp"
#include "audio/speech/police_unit_sound_registration.hpp"

#include "platform/game_memory.hpp"

namespace cpa
{
SoundAiRegistrationUpdate PoliceUnitSoundRegistration::Synchronize(
    native::AICopManager* copManager,
    native::IVehicle* playerVehicle,
    native::ISimable* playerSimable,
    bool shouldRegister
)
{
    SoundAiRegistrationUpdate update{};
    native::IActivity* desiredActivity = shouldRegister ? m_speech.ResolveActivity(copManager) : nullptr;
    const bool validIdentity = GameMemory::IsReadable(playerVehicle) && GameMemory::IsReadable(playerSimable);

    if (shouldRegister && !desiredActivity)
    {
        update.activityUnavailable = true;
    }
    if (shouldRegister && desiredActivity && validIdentity && IsRegisteredFor(
            desiredActivity,
            playerVehicle,
            playerSimable
        ))
    {
        m_speech.SynchronizeVehicleVoice(activity_, voiceActor_, vehicle_);
        update.activity = activity_;
        update.vehicle = vehicle_;
        return update;
    }

    if (IsRegistered())
    {
        update.previousActivity = activity_;
        update.previousVehicle = vehicle_;
        if (m_speech.IsSupportedActivity(activity_))
        {
            update.voiceActorRemoveAttempted = true;
            update.voiceActorRemoveSucceeded = m_speech.RemovePoliceVoiceActor(activity_, voiceActorId_);
        }
        if (ownsActivityAttachment_ && m_speech.IsSupportedActivity(activity_) && GameMemory::IsReadable(vehicle_))
        {
            update.detachAttempted = true;
            update.detachSucceeded = m_speech.DetachObject(
                activity_,
                reinterpret_cast<native::SimInterface*>(vehicle_)
            );
        }
        else
        {
            // A stock PlayerCar is already attached to SoundAI through its
            // native IAttachable. The voice registration borrows that graph
            // edge and must not detach an attachment owned by the game.
            update.staleRegistrationForgotten = !m_speech.IsSupportedActivity(activity_) || !GameMemory::IsReadable(
                                                    vehicle_
                                                );
        }
        activity_ = nullptr;
        vehicle_ = nullptr;
        simable_ = nullptr;
        voiceActorId_ = 0;
        voiceActor_ = nullptr;
        ownsActivityAttachment_ = false;
    }

    if (!shouldRegister || !desiredActivity || !validIdentity)
    {
        return update;
    }

    update.attachAttempted = true;
    update.activity = desiredActivity;
    update.vehicle = playerVehicle;
    update.activityAlreadyAttached = m_speech.IsObjectAttached(
        desiredActivity,
        reinterpret_cast<native::SimInterface*>(playerVehicle)
    );
    update.activityAttachSucceeded = update.activityAlreadyAttached || m_speech.AttachObject(
                                         desiredActivity,
                                         reinterpret_cast<native::SimInterface*>(playerVehicle)
                                     );
    const bool ownsActivityAttachment = update.activityAttachSucceeded && !update.activityAlreadyAttached;
    if (update.activityAttachSucceeded)
    {
        const auto voiceActor = m_speech.AddPoliceVoiceActor(desiredActivity, playerVehicle);
        update.voiceActorAddAttempted = voiceActor.attempted;
        update.voiceActorAddSucceeded = voiceActor.succeeded;
        update.voiceActorsBefore = voiceActor.actorsBefore;
        update.voiceActorsAfter = voiceActor.actorsAfter;
        update.voiceActorId = voiceActor.actorId;
        update.voiceActor = voiceActor.actor;
        update.attachSucceeded = voiceActor.succeeded;
        if (voiceActor.succeeded)
        {
            m_speech.SynchronizeVehicleVoice(desiredActivity, voiceActor.actor, playerVehicle);
        }
    }
    if (update.attachSucceeded)
    {
        activity_ = desiredActivity;
        vehicle_ = playerVehicle;
        simable_ = playerSimable;
        voiceActorId_ = update.voiceActorId;
        voiceActor_ = update.voiceActor;
        ownsActivityAttachment_ = ownsActivityAttachment;
    }
    else if (update.activityAttachSucceeded)
    {
        // Do not leave a half-registered PlayerCar in the native activity
        // graph. The caller retries unavailable voices on its registration
        // interval; keep the borrowed native PlayerCar attachment intact.
        if (update.voiceActorAddSucceeded)
        {
            m_speech.RemovePoliceVoiceActor(desiredActivity, update.voiceActorId);
        }
        if (ownsActivityAttachment)
        {
            m_speech.DetachObject(desiredActivity, reinterpret_cast<native::SimInterface*>(playerVehicle));
        }
    }
    return update;
}

bool PoliceUnitSoundRegistration::IsRegistered() const
{
    return activity_ && vehicle_ && simable_;
}

bool PoliceUnitSoundRegistration::IsRegisteredFor(
    native::IActivity* activity,
    native::IVehicle* vehicle,
    native::ISimable* simable
) const
{
    return IsRegistered() && activity_ == activity && vehicle_ == vehicle && simable_ == simable && voiceActorId_ != 0
           && m_speech.HasVoiceActor(activity_, voiceActorId_, voiceActor_);
}

native::IActivity* PoliceUnitSoundRegistration::GetActivity() const
{
    return activity_;
}

native::IVehicle* PoliceUnitSoundRegistration::GetVehicle() const
{
    return vehicle_;
}

native::ISimable* PoliceUnitSoundRegistration::GetSimable() const
{
    return simable_;
}

native::EAXCop* PoliceUnitSoundRegistration::GetVoiceActor() const
{
    return voiceActor_;
}

native::IActivity* PoliceUnitSoundRegistration::ResolveActivity(native::AICopManager* copManager) const
{
    return m_speech.ResolveActivity(copManager);
}
} // namespace cpa
