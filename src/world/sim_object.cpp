#include "world/sim_object.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
native::SimInterface* SimObjectView::FindInterface(native::InterfaceHandle* handle) const
{
    using Find = native::SimInterface*(CPA_THISCALL*)(native::SimObject*, native::InterfaceHandle*);
    const auto find = GameMemory::GetRebasedFunction<Find>(game::address::function::FindInterface);
    if (!GameMemory::IsReadable(m_object) || !handle || !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(find)
        ))
    {
        return nullptr;
    }
    return find(m_object, handle);
}
} // namespace cpa::nfs
