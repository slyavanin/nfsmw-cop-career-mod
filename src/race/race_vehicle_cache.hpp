#pragma once
#include "vehicle/vehicle.hpp"

namespace cpa::nfs
{
class RaceVehicleCache final
{
public:
    using RetainVehicle = bool (*)(const IVehicleView&);
    static bool InstallRetentionPolicy(RetainVehicle policy);
};
} // namespace cpa::nfs
