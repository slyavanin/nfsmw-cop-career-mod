#pragma once

#include <cstdint>

namespace cpa {

enum class EPursuitTargetSource : std::uint8_t {
    Unknown,
    Race,
    FreeRoam,
};

}  // namespace cpa
