#pragma once

#include <NFSMWSDK/Game.MW05/Types.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05
{
class VehicleAudioState
{
public:
    static constexpr std::size_t SirenModeOffset = 0x1F4u;
    static constexpr std::size_t TypeOffset = 0x228u;
    static constexpr std::size_t EnabledOffset = 0x22Du;

    static constexpr std::size_t MinimumReadableSize = 0x22Eu;

    int& GetSirenMode()
    {
        return GetField<int>(this, SirenModeOffset);
    }

    int GetSirenMode() const
    {
        return GetField<int>(this, SirenModeOffset);
    }

    int GetType() const
    {
        return GetField<int>(this, TypeOffset);
    }

    std::uint8_t GetEnabled() const
    {
        return GetField<std::uint8_t>(this, EnabledOffset);
    }
};
} // namespace NFSMWSDK::MW05
