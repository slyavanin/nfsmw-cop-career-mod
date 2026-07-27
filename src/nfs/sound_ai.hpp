#pragma once

namespace cpa::nfs {

// Narrow adapter over the SoundAI IActivity interface owned by
// AICopManager. It deliberately exposes only speech registration; AI vehicle
// ownership and pursuit membership belong to other systems.
class SoundAiFacade {
public:
    void* ResolveActivity(void* copManager) const;
    bool IsSupportedActivity(void* activity) const;
    bool AttachVehicle(void* activity, void* vehicle) const;
    bool DetachVehicle(void* activity, void* vehicle) const;

private:
    static bool IsUsableInterface(void* object);
};

}  // namespace cpa::nfs
