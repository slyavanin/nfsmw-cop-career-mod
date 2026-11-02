#pragma once
#include "platform/sdk.hpp"

#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>

namespace cpa::nfs
{
// Entry point to borrowed simulation/vehicle interfaces. No world pointers are stored.
class CVehicleSystem final
{
public:
    ISimable GetSimable(native::ISimable* object) const
    {
        return ISimable(object);
    }

    IVehicle GetVehicle(native::IVehicle* object) const
    {
        return IVehicle(object);
    }

    IVehicle FindVehicle(const ISimable& simable) const
    {
        return IVehicle::Find(simable);
    }

    bool IsPoliceName(const char* name) const
    {
        return IVehicle::IsPoliceName(name);
    }
};
} // namespace cpa::nfs
