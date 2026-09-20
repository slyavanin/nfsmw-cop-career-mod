#pragma once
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
    explicit VoiceRegistryView(
    void* object) :
        m_object(object)
    {
    }
    void* m_object;
};
} // namespace cpa::nfs
