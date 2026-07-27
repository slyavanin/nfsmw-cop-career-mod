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
        if (soundAi_.IsSupportedActivity(activity_) &&
            GameMemory::IsReadable(vehicle_)) {
            update.detachAttempted = true;
            update.detachSucceeded =
                soundAi_.DetachVehicle(activity_, vehicle_);
        } else {
            // The world may destroy SoundAI or PlayerCar before the next HUD
            // pass. Never invoke a virtual method through either stale
            // object; the native attachment graph dies with its owner.
            update.staleRegistrationForgotten = true;
        }
        activity_ = nullptr;
        vehicle_ = nullptr;
        simable_ = nullptr;
    }

    if (!shouldRegister || !desiredActivity ||
        !validIdentity) {
        return update;
    }

    update.attachAttempted = true;
    update.activity = desiredActivity;
    update.vehicle = playerVehicle;
    update.attachSucceeded =
        soundAi_.AttachVehicle(
            desiredActivity, playerVehicle);
    if (update.attachSucceeded) {
        activity_ = desiredActivity;
        vehicle_ = playerVehicle;
        simable_ = playerSimable;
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

void* PoliceUnitSoundRegistration::ResolveActivity(
    void* copManager) const {
    return soundAi_.ResolveActivity(copManager);
}

}  // namespace cpa
