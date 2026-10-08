#include "platform/mw05/types.hpp"
#include "audio/speech/police_bullhorn_controller.hpp"

namespace cpa
{
namespace
{
constexpr std::uint32_t kMinimumRepeatIntervalMs = 3000;

constexpr std::uint32_t kUnavailableVoiceRetryMs = 1000;
} // namespace

void PoliceBullhornController::Configure(std::uint32_t initialDelayMs, std::uint32_t repeatIntervalMs)
{
    initialDelayMs_ = initialDelayMs;
    repeatIntervalMs_ = repeatIntervalMs < kMinimumRepeatIntervalMs ? kMinimumRepeatIntervalMs : repeatIntervalMs;
}

void PoliceBullhornController::Clear()
{
    pursuit_ = nullptr;
    voiceActor_ = nullptr;
    nextRequestAt_ = 0;
}

PoliceBullhornUpdate PoliceBullhornController::Synchronize(
    native::IActivity* soundAiActivity,
    native::EAXCop* voiceActor,
    native::IPursuit* pursuit,
    bool pursuitActive,
    bool commandEligible,
    std::uint32_t now
)
{
    PoliceBullhornUpdate update{};
    if (!pursuitActive || !pursuit)
    {
        Clear();
        return update;
    }

    if (pursuit_ != pursuit)
    {
        pursuit_ = pursuit;
        nextRequestAt_ = now + initialDelayMs_;
        update.pursuitChanged = true;
    }
    if (voiceActor_ != voiceActor)
    {
        voiceActor_ = voiceActor;
        if (!update.pursuitChanged)
        {
            nextRequestAt_ = now + kUnavailableVoiceRetryMs;
        }
    }
    if (!commandEligible || !HasDeadlineReached(nextRequestAt_, now))
    {
        return update;
    }

    update.speech = m_speech.DispatchBullhorn(soundAiActivity, voiceActor, pursuit);
    if (update.speech.invoked)
    {
        nextRequestAt_ = now + repeatIntervalMs_;
    }
    else
    {
        // Registration and the native pursuit voice context can become ready
        // one or two frames after PlayerCar enters the world. Retry without
        // restarting the longer first-command delay.
        nextRequestAt_ = now + kUnavailableVoiceRetryMs;
        update.retryScheduled = true;
    }
    return update;
}

bool PoliceBullhornController::HasDeadlineReached(std::uint32_t deadline, std::uint32_t now)
{
    return static_cast<std::int32_t>(now - deadline) >= 0;
}
} // namespace cpa
