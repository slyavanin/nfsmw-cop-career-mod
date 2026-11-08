#pragma once
#include "platform/sdk.hpp"

namespace cpa::nfs
{

class RacerTireDamage final
{
public:
    static bool Install();
    static void Update(const IVehicle& vehicle);
};
}
