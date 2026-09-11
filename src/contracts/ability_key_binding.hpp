#pragma once

#include <cstddef>
#include <cstdint>

namespace cpa {

inline constexpr std::size_t AbilityKeyCount = 4;

struct AbilityKeyBinding {
    int configuredKey;
    int originalKey;
    std::uint8_t* instruction;
};

}  // namespace cpa
