#pragma once

#include <cstdint>

namespace cpa {

enum class PoliceOperationType : std::uint8_t
{
    Intercept,
    Sweep,
    TimedContainment,
    HighRisk,
    Warrant,
};

}  // namespace cpa
