#pragma once
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>

namespace cpa::nfs
{
class RaceVehicleCache final
{
public:
    using RetainVehicle = bool (*)(const IVehicle&);
    static bool InstallRetentionPolicy(RetainVehicle policy);
};
} // namespace cpa::nfs
