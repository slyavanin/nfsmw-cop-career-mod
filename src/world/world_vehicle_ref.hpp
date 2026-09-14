#pragma once
#include <cstdint>

namespace cpa
{
// Native Simable serial plus the world lifetime in which it was observed.
// Contains no borrowed pointers. Zero is an empty reference.
struct WorldVehicleRef
{
    std::uint32_t handle = 0;
    std::uint32_t generation = 0;
};
} // namespace cpa
