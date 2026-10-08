#include "audio/speech/voice_registry.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/sound_ai.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::SoundAI;

VoiceRegistryView VoiceRegistryView::Get()
{
    return VoiceRegistryView(
        reinterpret_cast<native::VoiceRegistry*>(reinterpret_cast<void*>(GameMemory::Rebase(Profile::VoiceRegistry)))
    );
}

bool VoiceRegistryView::CanExchange() const
{
    return GameMemory::IsReadable(m_object, 8) && game::GetField<void*>(m_object, Profile::VoiceRegistryEntries) &&
           GameMemory::MatchesCode(Profile::RegisterVoice, Profile::RegisterVoiceSignature) && GameMemory::MatchesCode(
               Profile::UnregisterVoice,
               Profile::UnregisterVoiceSignature
           );
}

void VoiceRegistryView::Register(int id) const
{
    GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(void*, int)>(Profile::RegisterVoice)(m_object, id);
}

void VoiceRegistryView::Unregister(int id) const
{
    GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(void*, int)>(Profile::UnregisterVoice)(m_object, id);
}
} // namespace cpa::nfs
