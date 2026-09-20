#include "career/phone.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/addresses.hpp"
#include "frontend/frontend_database.hpp"
#include <cstring>

namespace cpa::nfs
{
namespace
{
using QueueFn = void(CPA_THISCALL*)(void*, unsigned);

void* ResolveContext()
{
    auto** slot = reinterpret_cast<void**>(GameMemory::Rebase(game::address::global::SmsContext));
    return GameMemory::IsReadable(slot) ? *slot : nullptr;
}
}

bool Phone::AddMessageSource(MessageSource source, void* owner)
{
    return m_sources.Add(source, owner);
}

bool Phone::AddApplication(
    unsigned firstId,
    unsigned count,
    MessageSource records,
    SessionSource session,
    SaveMessages save,
    void* owner
)
{
    if (!owner || !records || !session || !save || !count || firstId >= 255u || count > 255u - firstId)
    {
        return false;
    }
    for (const auto& app : m_applications)
    {
        if (!app.owner)
        {
            continue;
        }
        if (app.owner == owner)
        {
            return app.records == records && app.session == session && app.save == save && app.firstId == firstId && app
                   .count == count;
        }
        if (firstId < app.firstId + app.count && app.firstId < firstId + count)
        {
            return false;
        }
    }
    for (auto& app : m_applications)
    {
        if (app.owner)
        {
            continue;
        }
        app.phone = this;
        app.owner = owner;
        app.records = records;
        app.session = session;
        app.save = save;
        app.firstId = firstId;
        app.count = count;
        if (m_sources.Add(&ResolveApplication, &app))
        {
            return true;
        }
        app = {};
        return false;
    }
    return false;
}

void Phone::RemoveMessageSource(void* owner)
{
    for (auto& app : m_applications)
    {
        if (app.owner != owner)
        {
            continue;
        }
        if (Synchronize(app) && app.dirty)
        {
            app.save(app.owner);
        }
        m_sources.Remove(&app);
        app = {};
        return;
    }
    m_sources.Remove(owner);
}

void Phone::Update()
{
    const auto now = GetTickCount();
    constexpr std::uint32_t retryMilliseconds = 1000u;
    const bool retry = now - m_lastAttempt >= retryMilliseconds;
    if (retry)
    {
        m_lastAttempt = now;
    }
    const bool ready = retry && FrontendDatabaseView::Get().GetUserProfile().GetNativeObject() && CanQueueMessage();
    for (auto& app : m_applications)
    {
        if (!app.owner || !Synchronize(app))
        {
            continue;
        }
        if (ready)
        {
            for (unsigned i = 0; i < app.count; ++i)
            {
                if (app.snapshot[i].flags == PhoneMessage::Pending)
                {
                    QueueMessage(app.firstId + i);
                }
            }
            Synchronize(app);
        }
        // Save UI changes even while the delivery queue is unavailable.
        if (app.dirty && app.save(app.owner))
        {
            app.dirty = false;
        }
    }
}

void Phone::SetOriginalMessageLookup(const void* lookup)
{
    m_originalLookup = lookup;
}

PhoneMessage* Phone::FindMessage(void* nativeCareer, unsigned id) const
{
    PhoneMessage* message = nullptr;
    if (m_sources.Resolve(id, message))
    {
        return message;
    }
    using Lookup = PhoneMessage*(CPA_THISCALL*)(void*, unsigned);
    const auto* original = m_originalLookup.load();
    const auto address = original
                             ? original
                             : reinterpret_cast<const void*>(GameMemory::Rebase(
                                 game::address::function::GetSmsMessage
                             ));
    if (!GameMemory::IsExecutableAddress(address))
    {
        return nullptr;
    }
    // During hook installation the patched entry may already redirect here,
    // while its trampoline has not been published yet. Never recurse into it.
    if (!original && (!GameMemory::IsReadable(address, 1) || *static_cast<const std::uint8_t*>(address) == 0xE9u))
    {
        return nullptr;
    }
    return reinterpret_cast<Lookup>(const_cast<void*>(address))(nativeCareer, id);
}

bool Phone::CanQueueMessage() const
{
    const auto queue = GameMemory::RebasedFunction<QueueFn>(game::address::function::QueueSmsMessage);
    return ResolveContext() && GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(queue));
}

bool Phone::QueueMessage(unsigned id) const
{
    auto* context = ResolveContext();
    const auto queue = GameMemory::RebasedFunction<QueueFn>(game::address::function::QueueSmsMessage);
    if (!context || !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(queue)))
    {
        return false;
    }
    // Stock queued delivery (0x6202C9). The context owns the queue and removes
    // duplicate IDs; actual delivery and inbox flags are handled by native UI.
    queue(context, id);
    return true;
}

bool Phone::ResolveApplication(void* owner, unsigned id, PhoneMessage*& message)
{
    auto& app = *static_cast<Application*>(owner);
    if (id < app.firstId || id >= app.firstId + app.count)
    {
        return false;
    }
    message = app.phone->Synchronize(app) ? &app.native[id - app.firstId] : &app.phone->m_absent;
    return true;
}

bool Phone::Synchronize(Application& app)
{
    std::uint32_t identity = 0;
    if (!app.session(app.owner, identity))
    {
        app.bound = false;
        app.dirty = false;
        app.native = {};
        return false;
    }
    const bool rebound = !app.bound || app.identity != identity;
    if (rebound)
    {
        app.dirty = false;
    }
    for (unsigned i = 0; i < app.count; ++i)
    {
        PhoneMessage* stored = nullptr;
        app.records(app.owner, app.firstId + i, stored);
        auto& native = app.native[i];
        if (!stored)
        {
            native = {};
            app.snapshot[i] = {};
            continue;
        }
        if (rebound || std::memcmp(stored, &app.snapshot[i], sizeof(native)))
        {
            native = *stored;
            if (native.flags == PhoneMessage::Pending)
            {
                native.flags = 0u;
            }
            app.dirty = true;
        }
        else if ((stored->flags != PhoneMessage::Pending || native.flags != 0u) && std::memcmp(
                     &native,
                     stored,
                     sizeof(native)
                 ))
        {
            // Delivery/read/delete changes belong to the native phone. Pending
            // stays durable until native delivery sets flags=2 and emits its event.
            *stored = native;
            app.dirty = true;
        }
        app.snapshot[i] = *stored;
    }
    app.identity = identity;
    app.bound = true;
    return true;
}
} // namespace cpa::nfs
