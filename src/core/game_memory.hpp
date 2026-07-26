#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>

namespace cpa {

void InitializeGameMemory(HMODULE executable);
std::uintptr_t MainImageBase();
std::size_t MainImageSize();
std::uintptr_t Rebase(std::uintptr_t preferredAddress);
bool IsReadable(const void* address, std::size_t size = sizeof(void*));
bool IsExecutableProtection(DWORD protection);
bool IsExecutableAddress(const void* address);
bool IsExternalExecutableAddress(const void* address);

template <typename Function>
Function VirtualFunction(void* object, std::size_t slot) {
    if (!IsReadable(object)) return nullptr;
    auto** table = *reinterpret_cast<void***>(object);
    if (!IsReadable(table + slot)) return nullptr;
    return reinterpret_cast<Function>(table[slot]);
}

}  // namespace cpa
