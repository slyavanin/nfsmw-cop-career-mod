#include "audio/speech/speech_queue.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/sound_ai.hpp"
namespace cpa::nfs
{
using Profile = game::mw05::SoundAI;
bool SpeechEventView::Matches(
void* actor, std::uintptr_t descriptor) const
{
    // 713CEE: descriptor at +0; 713CFA: actor at +0C.
    return GameMemory::IsReadable(m_object, Profile::SpeechEventExtent) &&
           game::Field<void*>(m_object, Profile::SpeechEventActor) == actor &&
           (!descriptor || game::Field<std::uintptr_t>(m_object, Profile::EventDescriptor) == GameMemory::Rebase(descriptor));
}
SpeechSearchResult SpeechQueueView::Find(
void* actor, std::uintptr_t descriptor) const
{
    if (!GameMemory::IsReadable(m_object, 8))
        return SpeechSearchResult::Unreadable;
    auto* first = game::Field<void**>(m_object, Profile::QueueBegin);
    auto* last = game::Field<void**>(m_object, Profile::QueueEnd);
    const auto bytes = reinterpret_cast<std::uintptr_t>(last) - reinterpret_cast<std::uintptr_t>(first);
    if (!bytes)
        return SpeechSearchResult::Absent;
    if (bytes > 4096u || bytes % sizeof(void*) || !GameMemory::IsReadable(first, bytes))
        return SpeechSearchResult::Unreadable;
    for (auto* item = first; item != last; ++item)
        if (SpeechEventView(*item).Matches(actor, descriptor))
            return SpeechSearchResult::Found;
    return SpeechSearchResult::Absent;
}
} // namespace cpa::nfs
