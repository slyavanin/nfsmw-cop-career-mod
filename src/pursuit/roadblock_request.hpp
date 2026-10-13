#pragma once
#include "world/world_vehicle_ref.hpp"
#include <cstdint>

namespace cpa
{
enum class RoadblockRequestResult { Pending, Deployed, NoTarget, Busy, Denied };

// One player request. Native pursuit views are reacquired from the target each poll.
class RoadblockRequest final
{
public:
    RoadblockRequestResult Begin(WorldVehicleRef source);
    RoadblockRequestResult Poll(std::uint32_t elapsedMs);
    void ResetWorld() { *this = {}; }
private:
    WorldVehicleRef m_source{}, m_target{};
    std::uint64_t m_operation = 0;
    std::uintptr_t m_pursuitIdentity = 0; // Equality only; never dereferenced.
    int m_deployed = 0;
    std::uint32_t m_age = 0;
};
}
