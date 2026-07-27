#pragma once

#include <cstddef>
#include <cstdint>

namespace cpa {

class CodePatcher final {
public:
    static void WriteRelativeJump(
        std::uint8_t* instruction, const void* destination);

    static bool Patch(
        std::uintptr_t preferredAddress,
        const std::uint8_t* expected,
        const std::uint8_t* replacement,
        std::size_t size,
        bool restoring);
};

}  // namespace cpa
