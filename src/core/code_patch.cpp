#include "core/code_patch.hpp"

#include <windows.h>

#include <cstring>

#include "core/game_memory.hpp"

namespace cpa {

void CodePatcher::WriteRelativeJump(
    std::uint8_t* instruction, const void* destination) {
    instruction[0] = 0xE9;
    const auto displacement = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(destination) -
        reinterpret_cast<std::intptr_t>(instruction + 5));
    std::memcpy(
        instruction + 1, &displacement,
        sizeof(displacement));
}

bool CodePatcher::Patch(
    std::uintptr_t preferredAddress,
    const std::uint8_t* expected,
    const std::uint8_t* replacement,
    std::size_t size,
    bool restoring) {
    auto* address = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(preferredAddress));
    const auto* required = restoring ? replacement : expected;
    const auto* value = restoring ? expected : replacement;
    if (!GameMemory::IsReadable(address, size) ||
        std::memcmp(address, required, size) != 0) {
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            address, size, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        return false;
    }
    std::memcpy(address, value, size);
    DWORD ignored = 0;
    VirtualProtect(address, size, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), address, size);
    return true;
}

}  // namespace cpa
