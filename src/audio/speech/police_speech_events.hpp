#pragma once
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Types/PoliceSpeechSpec.h>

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

using NFSMODSDK::MW05::PoliceSpeechEvent;
using NFSMODSDK::MW05::PoliceSpeechSpec;

const PoliceSpeechSpec& GetPoliceSpeechSpec(PoliceSpeechEvent event);
const char* GetSpeechDeliveryName(SpeechDelivery result);
}
