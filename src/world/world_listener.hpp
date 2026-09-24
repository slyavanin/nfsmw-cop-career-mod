#pragma once
#include <cstdint>

namespace cpa
{
struct IWorldListener
{
    virtual ~IWorldListener() = default;
    // Generation changed, not permission to dereference the previous world.
    virtual void OnWorldGenerationChanged(std::uint32_t previous, std::uint32_t current) = 0;
};
} // namespace cpa
