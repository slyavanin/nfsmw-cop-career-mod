#pragma once

namespace cpa::nfs
{
class IVehicleView;

class RacerTireDamage final
{
public:
    static bool Install();
    static void Update(const IVehicleView& vehicle);
};
}
