#include "vehicle/vehicle_interface_handles.hpp"

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Addresses.h>

namespace cpa::nfs
{
namespace
{
native::InterfaceHandle* ResolveHandle(std::uintptr_t address)
{
    using GetHandle = native::InterfaceHandle*(NFSMOD_CDECL*)();
    const auto get = GameMemory::GetRebasedFunction<GetHandle>(address);
    return get ? get() : nullptr;
}
} // namespace

VehicleInterfaceHandles VehicleInterfaceHandles::Resolve()
{
    VehicleInterfaceHandles handles;
    handles.m_pPursuitAI = ResolveHandle(mw05::address::function::GetPursuitAiInterfaceHandle);
    handles.m_pAttachable = ResolveHandle(mw05::address::function::GetAttachableInterfaceHandle);
    handles.m_pPerpetrator = ResolveHandle(mw05::address::function::GetPerpetratorInterfaceHandle);
    return handles;
}

bool VehicleInterfaceHandles::IsValid() const
{
    return m_pPursuitAI && m_pAttachable && m_pPerpetrator;
}
} // namespace cpa::nfs
