#pragma once

#include <cstdint>

namespace cpa {

struct PoliceAbilityBinding {
    int configuredKey;
    int originalKey;
    std::uint8_t* instruction;
};

}  // namespace cpa
