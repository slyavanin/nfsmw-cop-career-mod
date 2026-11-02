#include "audio/speech/voice_registry.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Abi/SoundAI.h>

namespace cpa::nfs
{
using Profile = mw05::abi::SoundAI;

VoiceRegistryView VoiceRegistryView::Get()
{
    return VoiceRegistryView(
        reinterpret_cast<native::VoiceRegistry*>(reinterpret_cast<void*>(GameMemory::Rebase(Profile::VoiceRegistry)))
    );
}

bool VoiceRegistryView::CanExchange() const
{
    return GameMemory::IsReadable(m_object, 8) && mw05::GetField<void*>(m_object, Profile::VoiceRegistryEntries) &&
           GameMemory::MatchesCode(Profile::RegisterVoice, Profile::RegisterVoiceSignature) && GameMemory::MatchesCode(
               Profile::UnregisterVoice,
               Profile::UnregisterVoiceSignature
           );
}

void VoiceRegistryView::Register(int id) const
{
    GameMemory::GetRebasedFunction<void(NFSMOD_THISCALL*)(void*, int)>(Profile::RegisterVoice)(m_object, id);
}

void VoiceRegistryView::Unregister(int id) const
{
    GameMemory::GetRebasedFunction<void(NFSMOD_THISCALL*)(void*, int)>(Profile::UnregisterVoice)(m_object, id);
}
} // namespace cpa::nfs
