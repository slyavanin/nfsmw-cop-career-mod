#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>

namespace cpa
{
// Owns all access to the running speed.exe image. Keeping the image base
// private prevents address rebasing and page validation from becoming
// unrelated global state.
class GameMemory final
{
public:
    static void Initialize(HMODULE executable);
    static std::uintptr_t ImageBase();
    static std::size_t ImageSize();
    static std::uintptr_t Rebase(std::uintptr_t preferredAddress);
    static bool IsReadable(const void* address, std::size_t size = sizeof(void*));
    static bool IsExecutableProtection(DWORD protection);
    static bool IsExecutableAddress(const void* address);
    static bool IsExternalExecutableAddress(const void* address);

    template <typename Function>
    static Function VirtualFunction(void* object, std::size_t slot)
    {
        if (!IsReadable(object))
        {
            return nullptr;
        }
        auto** table = *reinterpret_cast<void***>(object);
        if (!IsReadable(table + slot))
        {
            return nullptr;
        }
        return reinterpret_cast<Function>(table[slot]);
    }

private:
    static GameMemory& Instance();

    std::uintptr_t imageBase_ = 0;
};
} // namespace cpa
