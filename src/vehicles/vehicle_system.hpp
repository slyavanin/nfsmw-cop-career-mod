#pragma once

#include "nfs/vehicle.hpp"

namespace cpa::nfs
{
// Entry point to borrowed simulation/vehicle interfaces. No world pointers are stored.
class CVehicleSystem final
{
public:
    ISimableView GetSimable(
    native::ISimable* object
    ) const
    {
        return ISimableView(object);
    }
    IVehicleView GetVehicle(
    native::IVehicle* object
    ) const
    {
        return IVehicleView(object);
    }
    IVehicleView FindVehicle(
    const ISimableView& simable
    ) const
    {
        return IVehicleView::Find(simable);
    }
    bool IsPoliceName(
    const char* name
    ) const
    {
        return IVehicleView::IsPoliceName(name);
    }
};
} // namespace cpa::nfs
