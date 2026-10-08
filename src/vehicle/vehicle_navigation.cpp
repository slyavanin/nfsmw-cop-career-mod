#include "vehicle/vehicle_navigation.hpp"
#include "vehicle/vehicle.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/sound_ai.hpp"

namespace cpa::nfs
{
VehicleNavigationView VehicleNavigationView::Find(const IVehicleView& vehicle)
{
    return VehicleNavigationView(
        static_cast<native::VehicleNavigation*>(vehicle.FindInterface(game::mw05::SoundAI::NavigationHandle))
    );
}

RoadNavigationView VehicleNavigationView::GetRoadNavigation() const
{
    using Get = native::RoadNavigation*(CPA_THISCALL*)(native::VehicleNavigation*);
    const auto get = GameMemory::GetExecutableVirtualFunction<Get>(m_object, game::mw05::SoundAI::NavigationRoadNavSlot);
    return RoadNavigationView(
        get && reinterpret_cast<std::uintptr_t>(get) != GameMemory::Rebase(game::address::function::PureCall)
            ? get(m_object)
            : nullptr
    );
}
} // namespace cpa::nfs
