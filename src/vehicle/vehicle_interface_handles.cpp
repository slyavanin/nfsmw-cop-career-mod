#include "vehicle/vehicle_interface_handles.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/addresses.hpp"

namespace cpa::nfs
{
namespace
{
native::InterfaceHandle* ResolveHandle(std::uintptr_t address)
{
    using GetHandle = native::InterfaceHandle*(CPA_CDECL*)();
    const auto get = GameMemory::GetRebasedFunction<GetHandle>(address);
    return get ? get() : nullptr;
}
} // namespace

VehicleInterfaceHandles VehicleInterfaceHandles::Resolve()
{
    VehicleInterfaceHandles handles;
    handles.m_pPursuitAI = ResolveHandle(game::address::function::GetPursuitAiInterfaceHandle);
    handles.m_pAttachable = ResolveHandle(game::address::function::GetAttachableInterfaceHandle);
    handles.m_pPerpetrator = ResolveHandle(game::address::function::GetPerpetratorInterfaceHandle);
    return handles;
}

bool VehicleInterfaceHandles::IsValid() const
{
    return m_pPursuitAI && m_pAttachable && m_pPerpetrator;
}
} // namespace cpa::nfs
