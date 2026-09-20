#pragma once
#include <cstdint>
namespace cpa::nfs
{
// Borrowed events/queue; native code owns and may remove their entries.
class SpeechEventView final
{
public:
    explicit SpeechEventView(
    void* object) :
        m_object(object)
    {
    }
    static SpeechEventView Pending();
    static SpeechEventView Playing();
    bool Matches(void* actor, std::uintptr_t descriptor) const;

private:
    void* m_object;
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
    void* object) :
        m_object(object)
    {
    }
    static SpeechSearchResult FindQueued(void* actor, std::uintptr_t descriptor);
    static bool CanClearPoliceQueues();
    // Requires CanClearPoliceQueues() before starting the reset transaction.
    static void ClearPoliceQueues();
    SpeechSearchResult Find(void* actor, std::uintptr_t descriptor) const;

private:
    void* m_object;
};
} // namespace cpa::nfs
