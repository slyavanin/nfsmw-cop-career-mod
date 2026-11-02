#pragma once

#include <NFSMWSDK/Game.MW05/Types.h>
#include <NFSMWSDK/Game.MW05/Types/PhysicsVehicle.h>
#include <NFSMWSDK/Game.MW05/Types/VehicleAudioState.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05
{
class ActiveVehicleAudioComponent
{
public:
    static constexpr std::size_t VehicleOffset = 0x08u;
    static constexpr std::size_t StateOffset = 0x14u;

    static constexpr std::size_t MinimumReadableSize = 0x18u;

    PhysicsVehicle* GetVehicle() const
    {
        return GetField<PhysicsVehicle*>(this, VehicleOffset);
    }

    VehicleAudioState* GetState() const
    {
        return GetField<VehicleAudioState*>(this, StateOffset);
    }
};
} // namespace NFSMWSDK::MW05
