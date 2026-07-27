#pragma once

#include "nfs/sound_ai.hpp"

namespace cpa {

struct SoundAiRegistrationUpdate {
    void* previousActivity = nullptr;
    void* previousVehicle = nullptr;
    void* activity = nullptr;
    void* vehicle = nullptr;
    bool detachAttempted = false;
    bool detachSucceeded = false;
    bool attachAttempted = false;
    bool attachSucceeded = false;
    bool staleRegistrationForgotten = false;
    bool activityUnavailable = false;
};

// Maintains PlayerCar's voice-actor lifetime independently from both
// AICopManager's AI-owned vehicle roster and AIPursuit membership.
class PoliceUnitSoundRegistration {
public:
    SoundAiRegistrationUpdate Synchronize(
        void* copManager, void* playerVehicle,
        void* playerSimable, bool shouldRegister);

    bool IsRegistered() const;
    bool IsRegisteredFor(
        void* activity, void* vehicle,
        void* simable) const;
    void* Activity() const;
    void* Vehicle() const;
    void* Simable() const;
    void* ResolveActivity(void* copManager) const;

private:
    nfs::SoundAiFacade soundAi_{};
    void* activity_ = nullptr;
    void* vehicle_ = nullptr;
    void* simable_ = nullptr;
};

}  // namespace cpa
