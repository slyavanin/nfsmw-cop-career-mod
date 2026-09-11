#pragma once

#include <cstdint>

namespace cpa {

enum class EPolicePlayerLifecyclePhase : std::uint8_t
{
    Detached,
    Binding,
    Patrol,
    Pursuit,
    Suspended
};

}  // namespace cpa
