#pragma once

#include "nfs/sound_ai.hpp"

namespace cpa {

struct PoliceRadioPromotion {
    void* soundAi = nullptr;
    void* previousPursuit = nullptr;
    void* nativeAiPursuit = nullptr;
    void* selectedPursuit = nullptr;
    int previousState = -1;
    int focus = -1;
    int voiceActorCount = -1;
    bool attempted = false;
    bool attachedSelectedPursuit = false;
    bool promoted = false;
};

// Bridges the player's AI-racer pursuit into the stock police speech state
// machine. SoundAI normally keeps AI-racer pursuits only in mAIPursuit and
// drives dispatch/conversation exclusively from mPursuit (the local offender
// slot). This controller promotes only the pursuit selected by CopPlayerAlly,
// immediately after native SyncPursuit has completed.
class PoliceRadioController {
public:
    void SetPursuit(void* pursuit, bool active);
    void Clear();

    void* Pursuit() const;
    bool IsActive() const;

    PoliceRadioPromotion PromoteAfterNativeSync(
        void* soundAi);

private:
    nfs::SoundAiFacade soundAi_{};
    void* volatile pursuit_ = nullptr;
    volatile long active_ = 0;
};

}  // namespace cpa
