#include "vehicle/vehicle_navigation.hpp"
#include "vehicle/vehicle.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Abi/SoundAI.h>

namespace cpa::nfs
{
VehicleNavigationView VehicleNavigationView::Find(const IVehicleView& vehicle)
{
    return VehicleNavigationView(
        static_cast<native::VehicleNavigation*>(vehicle.FindInterface(mw05::abi::SoundAI::NavigationHandle))
    );
}

RoadNavigationView VehicleNavigationView::GetRoadNavigation() const
{
    using Get = native::RoadNavigation*(NFSMOD_THISCALL*)(native::VehicleNavigation*);
    const auto get = GameMemory::GetExecutableVirtualFunction<Get>(m_object, mw05::abi::SoundAI::NavigationRoadNavSlot);
    return RoadNavigationView(
        get && reinterpret_cast<std::uintptr_t>(get) != GameMemory::Rebase(mw05::address::function::PureCall)
            ? get(m_object)
            : nullptr
    );
}
} // namespace cpa::nfs
