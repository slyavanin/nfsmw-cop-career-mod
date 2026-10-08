#include "audio/speech/police_speech_events.hpp"
#include "platform/mw05/police_speech.hpp"

namespace cpa::nfs
{
const PoliceSpeechSpec& GetPoliceSpeechSpec(PoliceSpeechEvent event)
{
    return game::mw05::PoliceSpeech::Reports[static_cast<unsigned>(event)];
}

const char* GetSpeechDeliveryName(SpeechDelivery result)
{
    switch (result)
    {
    case SpeechDelivery::ContextNotReady:
        return "context-not-ready";
    case SpeechDelivery::QueueBusy:
        return "queue-busy";
    case SpeechDelivery::NativeRejected:
        return "native-rejected";
    case SpeechDelivery::Unsupported:
        return "unsupported-native-method";
    case SpeechDelivery::MissingSpeechData:
        return "missing-speech-data";
    case SpeechDelivery::Accepted:
        return "accepted";
    }
    return "unknown";
}
}
