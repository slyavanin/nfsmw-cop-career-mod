#pragma once
#include <cstdint>

namespace cpa::nfs
{
class IVehicleView;

// Values only; the owner must resolve the same world vehicle before restoring.
struct TireSuspensionOverride
{
    bool owned = false;
    bool previousPresent = false;
    std::uint32_t previousKey = 0;
};

class VehicleSuspension final
{
public:
    static bool IsAvailable();
    // Call after the driving task returns, never from a suspension callback.
    static bool EnableTireDamage(const IVehicleView& vehicle, TireSuspensionOverride& state);
    static bool Restore(const IVehicleView& vehicle, TireSuspensionOverride& state);
};
}
