#include "pursuit/police_unit_sound_registration.hpp"

#include "core/game_memory.hpp"

namespace cpa {

SoundAiRegistrationUpdate
PoliceUnitSoundRegistration::Synchronize(
    void* copManager, void* playerVehicle,
    void* playerSimable, bool shouldRegister) {
    SoundAiRegistrationUpdate update{};
    void* desiredActivity =
        shouldRegister
            ? soundAi_.ResolveActivity(copManager)
            : nullptr;
    const bool validIdentity =
        GameMemory::IsReadable(playerVehicle) &&
        GameMemory::IsReadable(playerSimable);

    if (shouldRegister && !desiredActivity) {
        update.activityUnavailable = true;
    }
    if (shouldRegister && desiredActivity && validIdentity &&
        IsRegisteredFor(
            desiredActivity, playerVehicle,
            playerSimable)) {
        update.activity = activity_;
        update.vehicle = vehicle_;
        return update;
    }

    if (IsRegistered()) {
        update.previousActivity = activity_;
        update.previousVehicle = vehicle_;
        if (soundAi_.IsSupportedActivity(activity_)) {
            update.voiceActorRemoveAttempted = true;
            update.voiceActorRemoveSucceeded =
                soundAi_.RemovePoliceVoiceActor(
                    activity_, voiceActorId_);
        }
        if (soundAi_.IsSupportedActivity(activity_) &&
            GameMemory::IsReadable(vehicle_)) {
            update.detachAttempted = true;
            update.detachSucceeded =
                soundAi_.DetachObject(activity_, vehicle_);
        } else {
            // The world may destroy SoundAI or PlayerCar before the next HUD
            // pass. Never invoke a virtual method through either stale
            // object; the native attachment graph dies with its owner.
            update.staleRegistrationForgotten = true;
        }
        activity_ = nullptr;
        vehicle_ = nullptr;
        simable_ = nullptr;
        voiceActorId_ = 0;
        voiceActor_ = nullptr;
    }

    if (!shouldRegister || !desiredActivity ||
        !validIdentity) {
        return update;
    }

    update.attachAttempted = true;
    update.activity = desiredActivity;
    update.vehicle = playerVehicle;
    update.activityAttachSucceeded =
        soundAi_.AttachObject(
            desiredActivity, playerVehicle);
    if (update.activityAttachSucceeded) {
        const auto voiceActor =
            soundAi_.AddPoliceVoiceActor(
                desiredActivity, playerVehicle);
        update.voiceActorAddAttempted =
            voiceActor.attempted;
        update.voiceActorAddSucceeded =
            voiceActor.succeeded;
        update.voiceActorsBefore =
            voiceActor.actorsBefore;
        update.voiceActorsAfter =
            voiceActor.actorsAfter;
        update.voiceActorId =
            voiceActor.actorId;
        update.voiceActor =
            voiceActor.actor;
        update.attachSucceeded =
            voiceActor.succeeded;
    }
    if (update.attachSucceeded) {
        activity_ = desiredActivity;
        vehicle_ = playerVehicle;
        simable_ = playerSimable;
        voiceActorId_ = update.voiceActorId;
        voiceActor_ = update.voiceActor;
    } else if (update.activityAttachSucceeded) {
        // Do not leave a half-registered PlayerCar in the native activity
        // graph. A failed EAXCop creation is stable for this world identity
        // and the caller suppresses retries until either object changes.
        if (update.voiceActorAddSucceeded) {
            soundAi_.RemovePoliceVoiceActor(
                desiredActivity, update.voiceActorId);
        }
        soundAi_.DetachObject(
            desiredActivity, playerVehicle);
    }
    return update;
}

bool PoliceUnitSoundRegistration::IsRegistered() const {
    return activity_ && vehicle_ && simable_;
}

bool PoliceUnitSoundRegistration::IsRegisteredFor(
    void* activity, void* vehicle,
    void* simable) const {
    return IsRegistered() &&
        activity_ == activity &&
        vehicle_ == vehicle &&
        simable_ == simable;
}

void* PoliceUnitSoundRegistration::Activity() const {
    return activity_;
}

void* PoliceUnitSoundRegistration::Vehicle() const {
    return vehicle_;
}

void* PoliceUnitSoundRegistration::Simable() const {
    return simable_;
}

void* PoliceUnitSoundRegistration::VoiceActor() const {
    return voiceActor_;
}

void* PoliceUnitSoundRegistration::ResolveActivity(
    void* copManager) const {
    return soundAi_.ResolveActivity(copManager);
}

}  // namespace cpa
