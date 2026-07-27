#include "pursuit/police_radio_controller.hpp"

#include <windows.h>

#include "core/game_memory.hpp"
#include "nfs/game_memory.hpp"
#include "nfs/pursuit.hpp"

namespace cpa {

void PoliceRadioController::SetPursuit(
    void* pursuit, bool active) {
    InterlockedExchangePointer(&pursuit_, pursuit);
    InterlockedExchange(
        &active_, active && pursuit ? 1L : 0L);
}

void PoliceRadioController::Clear() {
    InterlockedExchange(&active_, 0L);
    InterlockedExchangePointer(&pursuit_, nullptr);
}

void* PoliceRadioController::Pursuit() const {
    return InterlockedCompareExchangePointer(
        const_cast<void* volatile*>(&pursuit_),
        nullptr, nullptr);
}

bool PoliceRadioController::IsActive() const {
    return InterlockedCompareExchange(
               const_cast<volatile long*>(&active_),
               0L, 0L) != 0;
}

PoliceRadioPromotion
PoliceRadioController::PromoteAfterNativeSync(
    void* soundAi) {
    PoliceRadioPromotion result{};
    result.soundAi = soundAi;
    if (!IsActive() ||
        !soundAi_.IsSupportedPrimary(soundAi)) {
        return result;
    }

    void* selectedPursuit = Pursuit();
    if (!nfs::PursuitFacade::IsSupported(
            selectedPursuit)) {
        return result;
    }

    result.attempted = true;
    result.selectedPursuit = selectedPursuit;
    result.previousPursuit = game::Field<void*>(
        soundAi, game::layout::SoundAiPursuit);
    result.nativeAiPursuit = game::Field<void*>(
        soundAi, game::layout::SoundAiAiPursuit);
    result.previousState = game::Field<int>(
        soundAi, game::layout::SoundAiPursuitState);
    result.focus = game::Field<int>(
        soundAi, game::layout::SoundAiFocus);
    result.voiceActorCount =
        soundAi_.VoiceActorCount(
            static_cast<std::uint8_t*>(soundAi) +
            game::layout::SoundAiActivityInterface);

    if (result.nativeAiPursuit != selectedPursuit) {
        // Native SoundAI retains only the first non-local pursuit in
        // mAIPursuit. If several racers are being chased, explicitly attach
        // the player's selected pursuit before exposing it to the radio flow.
        result.attachedSelectedPursuit =
            soundAi_.AttachObject(
                static_cast<std::uint8_t*>(soundAi) +
                    game::layout::SoundAiActivityInterface,
                selectedPursuit);
        if (!result.attachedSelectedPursuit) {
            return result;
        }
    }

    game::Field<void*>(
        soundAi,
        game::layout::SoundAiPursuit) =
        selectedPursuit;
    result.promoted = true;
    return result;
}

}  // namespace cpa
