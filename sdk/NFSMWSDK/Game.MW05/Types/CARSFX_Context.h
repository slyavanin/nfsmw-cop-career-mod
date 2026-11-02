#pragma once

#include <NFSMWSDK/Game.MW05/Types.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05
{
class CARSFX_Context
{
public:
    static constexpr std::size_t MinimumReadableSize = 0x10u;
    static constexpr std::size_t OwnerTypeOffset = 0x0Cu;

    int GetOwnerType() const
    {
        return GetField<int>(this, OwnerTypeOffset);
    }
};
} // namespace NFSMWSDK::MW05
