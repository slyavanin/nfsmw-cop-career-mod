#include "career/sms_context.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
namespace
{
using QueueFn = void(NFSMOD_THISCALL*)(native::SmsContext*, unsigned);
}

SmsContextView SmsContextView::Get()
{
    auto** slot = reinterpret_cast<native::SmsContext**>(GameMemory::Rebase(mw05::address::global::SmsContext));
    return SmsContextView(GameMemory::IsReadable(slot) ? *slot : nullptr);
}

bool SmsContextView::CanQueue() const
{
    const auto queue = GameMemory::GetRebasedFunction<QueueFn>(mw05::address::function::QueueSmsMessage);
    return m_object && GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(queue));
}

bool SmsContextView::Queue(unsigned id) const
{
    if (!CanQueue())
    {
        return false;
    }
    // Native context owns queued delivery and duplicate suppression.
    GameMemory::GetRebasedFunction<QueueFn>(mw05::address::function::QueueSmsMessage)(m_object, id);
    return true;
}
} // namespace cpa::nfs
