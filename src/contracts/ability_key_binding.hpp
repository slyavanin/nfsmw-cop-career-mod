#pragma once

#include <cstdint>

namespace cpa {

struct AbilityKeyBinding {
    int configuredKey;
    int originalKey;
    std::uint8_t* instruction;
};

}  // namespace cpa
