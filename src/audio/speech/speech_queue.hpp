#pragma once
#include "platform/mw05/types.hpp"
#include <cstdint>
namespace cpa::nfs
{
// Borrowed events/queue; native code owns and may remove their entries.
class SpeechEventView final
{
public:
    explicit SpeechEventView(
    native::SpeechEvent* object) :
        m_object(object)
    {
    }
    static SpeechEventView Pending();
    static SpeechEventView Playing();
    bool Matches(native::EAXCop* actor, std::uintptr_t descriptor) const;

private:
    native::SpeechEvent* m_object;
};
enum class SpeechSearchResult
{
    Absent,
    Found,
    Unreadable
};
class SpeechQueueView final
{
public:
    explicit SpeechQueueView(
    native::SpeechQueue* object) :
        m_object(object)
    {
    }
    static SpeechSearchResult FindQueued(native::EAXCop* actor, std::uintptr_t descriptor);
    static bool CanClearPoliceQueues();
    // Requires CanClearPoliceQueues() before starting the reset transaction.
    static void ClearPoliceQueues();
    SpeechSearchResult Find(native::EAXCop* actor, std::uintptr_t descriptor) const;

private:
    native::SpeechQueue* m_object;
};
} // namespace cpa::nfs
