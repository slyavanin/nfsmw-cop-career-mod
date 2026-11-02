#include "audio/speech/speech_queue.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Abi/SoundAI.h>

namespace cpa::nfs
{
using Profile = mw05::abi::SoundAI;

SpeechEventView SpeechEventView::GetPending()
{
    auto** slot = reinterpret_cast<void**>(GameMemory::Rebase(Profile::PendingEvent));
    return SpeechEventView(reinterpret_cast<native::SpeechEvent*>(GameMemory::IsReadable(slot) ? *slot : nullptr));
}

SpeechEventView SpeechEventView::GetPlaying()
{
    auto** slot = reinterpret_cast<void**>(GameMemory::Rebase(Profile::SpeechRuntime));
    return SpeechEventView(
        reinterpret_cast<native::SpeechEvent*>(GameMemory::IsReadable(slot) && GameMemory::IsReadable(
                                                   *slot,
                                                   Profile::RuntimeExtent
                                               )
                                                   ? mw05::GetField<void*>(*slot, Profile::RuntimePlayingEvent)
                                                   : nullptr)
    );
}

bool SpeechEventView::Matches(native::EAXCop* actor, std::uintptr_t descriptor) const
{
    // 713CEE: descriptor at +0; 713CFA: actor at +0C.
    return GameMemory::IsReadable(m_object, Profile::SpeechEventExtent) && mw05::GetField<void
               *>(m_object, Profile::SpeechEventActor) == actor && (!descriptor || mw05::GetField<std::uintptr_t>(
                                                                        m_object,
                                                                        Profile::EventDescriptor
                                                                    ) == GameMemory::Rebase(descriptor));
}

SpeechSearchResult SpeechQueueView::FindQueued(native::EAXCop* actor, std::uintptr_t descriptor)
{
    for (std::uintptr_t offset = 0; offset < Profile::SpeechQueuesExtent; offset += Profile::SpeechQueueStride)
    {
        const SpeechQueueView queue(
            reinterpret_cast<native::SpeechQueue*>(GameMemory::Rebase(Profile::SpeechQueues + offset))
        );
        const auto result = queue.Find(actor, descriptor);
        if (result != SpeechSearchResult::Absent)
        {
            return result;
        }
    }
    return SpeechSearchResult::Absent;
}

bool SpeechQueueView::CanClearPoliceQueues()
{
    return GameMemory::MatchesCode(
        mw05::address::function::ClearPoliceSpeechQueue,
        mw05::profile::kExpectedClearPoliceSpeechQueue
    );
}

void SpeechQueueView::ClearPoliceQueues()
{
    GameMemory::GetRebasedFunction<void(NFSMOD_CDECL*)()>(mw05::address::function::ClearPoliceSpeechQueue)();
}

SpeechSearchResult SpeechQueueView::Find(native::EAXCop* actor, std::uintptr_t descriptor) const
{
    if (!GameMemory::IsReadable(m_object, 8))
    {
        return SpeechSearchResult::Unreadable;
    }
    auto* first = mw05::GetField<void**>(m_object, Profile::QueueBegin);
    auto* last = mw05::GetField<void**>(m_object, Profile::QueueEnd);
    const auto bytes = reinterpret_cast<std::uintptr_t>(last) - reinterpret_cast<std::uintptr_t>(first);
    if (!bytes)
    {
        return SpeechSearchResult::Absent;
    }
    if (bytes > 4096u || bytes % sizeof(void*) || !GameMemory::IsReadable(first, bytes))
    {
        return SpeechSearchResult::Unreadable;
    }
    for (auto* item = first; item != last; ++item)
    {
        if (SpeechEventView(reinterpret_cast<native::SpeechEvent*>(*item)).Matches(actor, descriptor))
        {
            return SpeechSearchResult::Found;
        }
    }
    return SpeechSearchResult::Absent;
}
} // namespace cpa::nfs
