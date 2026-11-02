#include "world/sim_object.hpp"
#include "platform/sdk.hpp"
#include <NFSMWSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
native::SimInterface* SimObjectView::FindInterface(native::InterfaceHandle* handle) const
{
    using Find = native::SimInterface*(NFSMW_THISCALL*)(native::SimObject*, native::InterfaceHandle*);
    const auto find = GameMemory::GetRebasedFunction<Find>(mw05::address::function::FindInterface);
    if (!GameMemory::IsReadable(m_object) || !handle || !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(find)
        ))
    {
        return nullptr;
    }
    return find(m_object, handle);
}
} // namespace cpa::nfs
