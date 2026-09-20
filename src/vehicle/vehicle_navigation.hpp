#pragma once
#include "platform/mw05/types.hpp"
#include "world/road_navigation_view.hpp"
namespace cpa::nfs
{
class IVehicleView;
class VehicleNavigationView final
{
public:
    static VehicleNavigationView Find(const IVehicleView& vehicle);
    RoadNavigationView GetRoadNavigation() const;

private:
    explicit VehicleNavigationView(
    native::VehicleNavigation* object) :
        m_object(object)
    {
    }
    native::VehicleNavigation* m_object;
};
} // namespace cpa::nfs
