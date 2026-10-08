#pragma once
#include "ui/frontend/frontend_listener.hpp"
#include "platform/borrowed_sources.hpp"

#include "core/serializer.hpp"
#include <cstdint>
#include <atomic>

namespace cpa::nfs
{
// Recovered SMSDatum record. The phone borrows it; native UI updates flags
// and order in place, so its owner must keep the address stable.
struct PhoneMessage final
{
    // Durable application state; never expose this flag to native SMSDatum.
    static constexpr std::uint8_t Pending = 0x80u;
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
class Phone final : public IFrontendListener
{
public:
    Phone() = default;
    Phone(const Phone&) = delete;
    Phone& operator=(const Phone&) = delete;
    // true means the application handled the ID, even if message is null.
    using MessageSource = bool (*)(void* owner, unsigned id, PhoneMessage*& message);
    bool AddMessageSource(MessageSource source, void* owner);
    // Applications provide content/storage; Phone owns delivery and native UI state.
    using SessionSource = bool (*)(void* owner, std::uint32_t& identity);
    using SaveMessages = bool (*)(void* owner);
    bool AddApplication(
        unsigned firstId,
        unsigned count,
        MessageSource records,
        SessionSource session,
        SaveMessages save,
        void* owner
    );
    void RemoveMessageSource(void* owner);
    void Update();

    void OnFrontendStartupCompleted() override
    {
        Update();
    }

    void SetOriginalMessageLookup(const void* lookup);
    PhoneMessage* FindMessage(void* nativeCareer, unsigned id) const;
    bool CanQueueMessage() const;
    // Resolves the live context on each call. true means queued, not delivered.
    bool QueueMessage(unsigned id) const;

private:
    struct Application
    {
        Phone* phone = nullptr;
        void* owner = nullptr;
        MessageSource records = nullptr;
        SessionSource session = nullptr;
        SaveMessages save = nullptr;
        unsigned firstId = 0, count = 0;
        std::uint32_t identity = 0;
        bool bound = false, dirty = false;
        std::array<PhoneMessage, 256> native{}, snapshot{};
    };

    static bool ResolveApplication(void* owner, unsigned id, PhoneMessage*& message);
    bool Synchronize(Application& application);
    std::array<Application, 16> m_applications{};
    PhoneMessage m_absent{};
    std::uint32_t m_lastAttempt = 0;
    BorrowedSources<MessageSource> m_sources;
    std::atomic<const void*> m_originalLookup{nullptr};
};
} // namespace cpa::nfs
