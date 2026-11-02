#pragma once

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK
{
// Rebasing is only valid for the executable named by Game.MW05/Addresses.h.
inline constexpr std::uintptr_t PreferredImageBase = 0x00400000u;
inline constexpr unsigned long PageProtectionMask = 0xFFu;

// Use only for still-opaque fields. Recovered fields belong to their SDK type.
template <typename T>
T& GetField(void* object, std::size_t offset)
{
    return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(object) + offset);
}

template <typename T>
const T& GetField(const void* object, std::size_t offset)
{
    return *reinterpret_cast<const T*>(static_cast<const std::uint8_t*>(object) + offset);
}
} // namespace NFSMWSDK
