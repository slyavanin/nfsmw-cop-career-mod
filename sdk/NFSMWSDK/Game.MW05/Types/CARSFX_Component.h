#pragma once

#include <NFSMWSDK/Game.MW05/Types.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05
{
// Native CARSFX objects are borrowed from the game; never allocate these
// partial declarations with C++ new or destroy them with delete.
class CARSFX_Component
{
public:
    static constexpr std::size_t NextOffset = 0x04u;
    static constexpr std::size_t KeyOffset = 0x20u;

    void*& GetNext()
    {
        return GetField<void*>(this, NextOffset);
    }

    void* GetNext() const
    {
        return GetField<void*>(this, NextOffset);
    }

    std::uint32_t& GetKey()
    {
        return GetField<std::uint32_t>(this, KeyOffset);
    }

    std::uint32_t GetKey() const
    {
        return GetField<std::uint32_t>(this, KeyOffset);
    }
};
} // namespace NFSMWSDK::MW05
