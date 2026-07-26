#pragma once

#include <cstddef>
#include <cstdint>

namespace cpa {

void WriteRelativeJump(
    std::uint8_t* instruction, const void* destination);

bool PatchCode(
    std::uintptr_t preferredAddress,
    const std::uint8_t* expected,
    const std::uint8_t* replacement,
    std::size_t size,
    bool restoring);

}  // namespace cpa
