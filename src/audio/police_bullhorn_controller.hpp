#pragma once

#include "nfs/mw05/types.hpp"

#include "core/constants/settings_constants.hpp"

#include <cstdint>

#include "nfs/sound_ai.hpp"

namespace cpa
{
struct PoliceBullhornUpdate
{
    bool pursuitChanged = false;
    bool retryScheduled = false;
    nfs::SoundAiBullhornUpdate speech{};
};

// Owns only the timing of PlayerCar loudspeaker requests. The actual voice is
// the native EAXCop actor registered by PoliceUnitSoundRegistration; no
// artificial AI police vehicle or AICopManager roster entry is created.
class PoliceBullhornController final
{
public:
    explicit PoliceBullhornController(const nfs::SoundAiFacade& speech) :
        m_speech(speech)
    {
    }

    PoliceBullhornController(const PoliceBullhornController&) = delete;
    PoliceBullhornController& operator=(const PoliceBullhornController&) = delete;
    void Configure(std::uint32_t initialDelayMs, std::uint32_t repeatIntervalMs);
    void Clear();

    PoliceBullhornUpdate Synchronize(
        native::IActivity* soundAiActivity,
        void* voiceActor,
        native::IPursuit* pursuit,
        bool pursuitActive,
        bool commandEligible,
        std::uint32_t now
    );

private:
    const nfs::SoundAiFacade& m_speech;
    static bool DeadlineReached(std::uint32_t deadline, std::uint32_t now);

    native::IPursuit* pursuit_ = nullptr;
    void* voiceActor_ = nullptr;
    std::uint32_t nextRequestAt_ = 0;
    std::uint32_t initialDelayMs_ = settings_constant::DefaultBullhornInitialDelayMs;
    std::uint32_t repeatIntervalMs_ = settings_constant::DefaultBullhornRepeatIntervalMs;
};
} // namespace cpa
