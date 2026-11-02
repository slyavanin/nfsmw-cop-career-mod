#pragma once
#include "platform/sdk.hpp"

namespace cpa::nfs
{
// Borrowed native registry. Validate both operations before exchanging a voice.
class VoiceRegistryView final
{
public:
    static VoiceRegistryView Get();
    bool CanExchange() const;
    void Register(int voiceId) const;
    void Unregister(int voiceId) const;

private:
    explicit VoiceRegistryView(native::VoiceRegistry* object) :
        m_object(object)
    {
    }

    native::VoiceRegistry* m_object;
};
} // namespace cpa::nfs
