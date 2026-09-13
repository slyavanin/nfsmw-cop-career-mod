#pragma once
#include "core/borrowed_sources.hpp"

#include "core/serializer.hpp"
#include <cstdint>
#include <atomic>

namespace cpa::nfs
{
// Recovered SMSDatum record. The phone borrows it; native UI updates flags
// and order in place, so its owner must keep the address stable.
struct PhoneMessage final
{
    std::uint8_t id = 255u;
    std::uint8_t flags = 0u;
    std::uint16_t order = 0u;

    void Serialize(Serializer& ser)
    {
        ser.Value("id", id);
        ser.Value("flags", flags);
        ser.Value("order", order);
    }
};
static_assert(sizeof(PhoneMessage) == 4);

// Process-lifetime interface to the native phone. No career rules, message
// ranges, text or persistence policy. Use on the frontend/gameplay thread.
class Phone final
{
public:
    Phone() = default;
    Phone(const Phone&) = delete;
    Phone& operator=(const Phone&) = delete;
    // true means the application handled the ID, even if message is null.
    using MessageSource = bool (*)(void* owner, unsigned id, PhoneMessage*& message);
    bool AddMessageSource(MessageSource source, void* owner);
    void RemoveMessageSource(void* owner) { m_sources.Remove(owner); }
    void SetOriginalMessageLookup(const void* lookup);
    PhoneMessage* FindMessage(void* nativeCareer, unsigned id) const;
    bool CanQueueMessage() const;
    // Resolves the live context on each call. true means queued, not delivered.
    bool QueueMessage(unsigned id) const;

private:
    BorrowedSources<MessageSource> m_sources;
    std::atomic<const void*> m_originalLookup{nullptr};
};
} // namespace cpa::nfs
