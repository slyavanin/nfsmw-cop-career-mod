#include "pursuit/police_unit_sound_registration.hpp"
#include "nfs/game.hpp"
#include "nfs/mw05/types.hpp"

#include "core/game_memory.hpp"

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
    native::IActivity* desiredActivity = shouldRegister ? g_pGame->pAI->pSoundAI->ResolveActivity(copManager) : nullptr;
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
        g_pGame->pAI->pSoundAI->SynchronizeVehicleVoice(activity_, voiceActor_, vehicle_);
        update.activity = activity_;
        update.vehicle = vehicle_;
        return update;
    }

    if (IsRegistered())
    {
        update.previousActivity = activity_;
        update.previousVehicle = vehicle_;
        if (g_pGame->pAI->pSoundAI->IsSupportedActivity(activity_))
        {
            update.voiceActorRemoveAttempted = true;
            update.voiceActorRemoveSucceeded = g_pGame->pAI->pSoundAI->RemovePoliceVoiceActor(activity_, voiceActorId_);
        }
        if (ownsActivityAttachment_ && g_pGame->pAI->pSoundAI->IsSupportedActivity(activity_) && GameMemory::IsReadable(vehicle_))
        {
            update.detachAttempted = true;
            update.detachSucceeded = g_pGame->pAI->pSoundAI->DetachObject(activity_, vehicle_);
        }
        else
        {
            // A stock PlayerCar is already attached to SoundAI through its
            // native IAttachable. The voice registration borrows that graph
            // edge and must not detach an attachment owned by the game.
            update.staleRegistrationForgotten = !g_pGame->pAI->pSoundAI->IsSupportedActivity(activity_) || !GameMemory::IsReadable(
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
    update.activityAlreadyAttached = g_pGame->pAI->pSoundAI->IsObjectAttached(desiredActivity, playerVehicle);
    update.activityAttachSucceeded = update.activityAlreadyAttached || g_pGame->pAI->pSoundAI->AttachObject(
                                         desiredActivity,
                                         playerVehicle
                                     );
    const bool ownsActivityAttachment = update.activityAttachSucceeded && !update.activityAlreadyAttached;
    if (update.activityAttachSucceeded)
    {
        const auto voiceActor = g_pGame->pAI->pSoundAI->AddPoliceVoiceActor(desiredActivity, playerVehicle);
        update.voiceActorAddAttempted = voiceActor.attempted;
        update.voiceActorAddSucceeded = voiceActor.succeeded;
        update.voiceActorsBefore = voiceActor.actorsBefore;
        update.voiceActorsAfter = voiceActor.actorsAfter;
        update.voiceActorId = voiceActor.actorId;
        update.voiceActor = voiceActor.actor;
        update.attachSucceeded = voiceActor.succeeded;
        if (voiceActor.succeeded)
        {
            g_pGame->pAI->pSoundAI->SynchronizeVehicleVoice(desiredActivity, voiceActor.actor, playerVehicle);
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
        // graph. A failed EAXCop creation is stable for this world identity
        // and the caller suppresses retries until either object changes.
        if (update.voiceActorAddSucceeded)
        {
            g_pGame->pAI->pSoundAI->RemovePoliceVoiceActor(desiredActivity, update.voiceActorId);
        }
        if (ownsActivityAttachment)
        {
            g_pGame->pAI->pSoundAI->DetachObject(desiredActivity, playerVehicle);
        }
    }
    return update;
}

bool PoliceUnitSoundRegistration::IsRegistered() const
{
    return activity_ && vehicle_ && simable_;
}

bool PoliceUnitSoundRegistration::IsRegisteredFor(native::IActivity* activity, native::IVehicle* vehicle, native::ISimable* simable) const
{
    return IsRegistered() && activity_ == activity && vehicle_ == vehicle && simable_ == simable && voiceActorId_ != 0
           && g_pGame->pAI->pSoundAI->HasVoiceActor(activity_, voiceActorId_, voiceActor_);
}

native::IActivity* PoliceUnitSoundRegistration::Activity() const
{
    return activity_;
}

native::IVehicle* PoliceUnitSoundRegistration::Vehicle() const
{
    return vehicle_;
}

native::ISimable* PoliceUnitSoundRegistration::Simable() const
{
    return simable_;
}

void* PoliceUnitSoundRegistration::VoiceActor() const
{
    return voiceActor_;
}

native::IActivity* PoliceUnitSoundRegistration::ResolveActivity(native::AICopManager* copManager) const
{
    return g_pGame->pAI->pSoundAI->ResolveActivity(copManager);
}
} // namespace cpa
