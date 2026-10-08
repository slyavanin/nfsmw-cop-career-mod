#include "career/sms_context.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
namespace
{
using QueueFn = void(CPA_THISCALL*)(native::SmsContext*, unsigned);
}

SmsContextView SmsContextView::Get()
{
    auto** slot = reinterpret_cast<native::SmsContext**>(GameMemory::Rebase(game::address::global::SmsContext));
    return SmsContextView(GameMemory::IsReadable(slot) ? *slot : nullptr);
}

bool SmsContextView::CanQueue() const
{
    const auto queue = GameMemory::GetRebasedFunction<QueueFn>(game::address::function::QueueSmsMessage);
    return m_object && GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(queue));
}

bool SmsContextView::Queue(unsigned id) const
{
    if (!CanQueue())
    {
        return false;
    }
    // Native context owns queued delivery and duplicate suppression.
    GameMemory::GetRebasedFunction<QueueFn>(game::address::function::QueueSmsMessage)(m_object, id);
    return true;
}
} // namespace cpa::nfs
