#pragma once
#include "platform/sdk.hpp"
#include <NFSMWSDK/Game.MW05/Types/PoliceSpeechSpec.h>

#include <array>
#include <cstdint>

namespace cpa::nfs
{
enum class SpeechDelivery : std::uint8_t
{
    ContextNotReady,
    QueueBusy,
    NativeRejected,
    Unsupported,
    MissingSpeechData,
    Accepted
};

using NFSMWSDK::MW05::PoliceSpeechEvent;
using NFSMWSDK::MW05::PoliceSpeechSpec;

const PoliceSpeechSpec& GetPoliceSpeechSpec(PoliceSpeechEvent event);
const char* GetSpeechDeliveryName(SpeechDelivery result);
}
