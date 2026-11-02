#pragma once

#include <NFSMWSDK/Game.MW05/Types.h>
#include <NFSMWSDK/Game.MW05/Types/VehicleAudioState.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05
{
class VehicleAudioSnapshot
{
public:
    static constexpr std::size_t SirenModeOffset = 0x2Cu;

    static constexpr std::size_t MinimumReadableSize = 0x30u;

    // Written by the native vehicle update at 0x0069467F and later copied
    // into VehicleAudioState::SirenMode by the frame commit at 0x004B181F.
    int& GetSirenMode()
    {
        return GetField<int>(this, SirenModeOffset);
    }

    int GetSirenMode() const
    {
        return GetField<int>(this, SirenModeOffset);
    }
};
} // namespace NFSMWSDK::MW05
