#pragma once

#include <windows.h>

#include <NFSMWSDK/Core/Memory.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK
{
// Owns all access to the running speed.exe image. Keeping the image base
// private prevents address rebasing and page validation from becoming
// unrelated global state.
class GameMemory final
{
public:
    static void Initialize(HMODULE executable);
    static std::uintptr_t GetImageBase();
    static std::size_t GetImageSize();
    static std::uintptr_t Rebase(std::uintptr_t preferredAddress);
    static bool IsReadable(const void* address, std::size_t size = sizeof(void*));
    static bool IsExecutableProtection(DWORD protection);
    static bool IsExecutableAddress(const void* address);
    static bool IsExternalExecutableAddress(const void* address);

    // Raw bytes use a resolved pointer; native code rebases a preferred
    // address and additionally requires an executable page.
    static bool MatchesBytes(const void* address, const std::uint8_t* expected, std::size_t size);
    static bool MatchesCode(std::uintptr_t preferredAddress, const std::uint8_t* expected, std::size_t size);

    template <std::size_t Size>
    static bool MatchesBytes(const void* address, const std::uint8_t (&expected)[Size])
    {
        return MatchesBytes(address, expected, Size);
    }

    template <std::size_t Size>
    static bool MatchesCode(std::uintptr_t preferredAddress, const std::uint8_t (&expected)[Size])
    {
        return MatchesCode(preferredAddress, expected, Size);
    }

    template <typename Function>
    static Function GetRebasedFunction(std::uintptr_t preferredAddress)
    {
        return reinterpret_cast<Function>(Rebase(preferredAddress));
    }

    // Use where the caller requires executable code as well as a readable
    // vtable. Object-specific checks (e.g. _purecall) still belong to its view.
    template <typename Function>
    static Function GetExecutableVirtualFunction(void* object, std::size_t slot)
    {
        const auto function = GetVirtualFunction<Function>(object, slot);
        return function && IsExecutableAddress(reinterpret_cast<const void*>(function)) ? function : nullptr;
    }

    template <typename Function>
    static Function GetVirtualFunction(void* object, std::size_t slot)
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
    static std::uintptr_t s_imageBase;
};
} // namespace NFSMWSDK
