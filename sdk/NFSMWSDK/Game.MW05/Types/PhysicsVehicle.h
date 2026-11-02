#pragma once

#include <NFSMWSDK/Game.MW05/Types.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05
{
class PhysicsVehicle
{
public:
    static constexpr std::size_t SimableOffset = 0x34u;

    static constexpr std::size_t MinimumReadableSize = 0x38u;

    NFSMWSDK::MW05::ISimable*& GetSimable()
    {
        return GetField<NFSMWSDK::MW05::ISimable*>(this, SimableOffset);
    }

    NFSMWSDK::MW05::ISimable* GetSimable() const
    {
        return GetField<NFSMWSDK::MW05::ISimable*>(this, SimableOffset);
    }
};
} // namespace NFSMWSDK::MW05
