#pragma once

#include <NFSMWSDK/Core/Vector3.h>
#include <NFSMWSDK/Core/NativeFunction.h>
#include <NFSMWSDK/Core/CallingConventions.h>

namespace NFSMWSDK::MW05::abi::racer_spike_avoidance
{
// speed.exe SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// Racer constructors 43D0AE/43D392 install these primary vtables. Both use
// AIVehiclePid::OnSteering(float), slot 15, ECX=primary, RET 4 at 42A7EF.
inline constexpr std::uintptr_t SteeringAddress = 0x0042A390;
inline constexpr std::uintptr_t SteeringSlots[] = {0x008923D4, 0x0089275C};
inline constexpr std::uint8_t SteeringSignature[] = {0x83,0xEC,0x44,0x55,0x56,0x8B,0xF1,0x8B,0x46,0x4C};
// 405310 (IVehicleAI::SetDriveTarget) writes interface+3C = primary+88;
// OnSteering reads primary+88 at 42A454. Scope an override to that call only.
inline constexpr std::size_t VehicleInterfaceOffset = 0x4C;
inline constexpr std::size_t DestinationOffset = 0x88;
inline constexpr std::uintptr_t SetDestinationAddress = 0x00405310;
inline constexpr std::uint8_t SetDestinationSignature[] = {0x8B,0x44,0x24,0x04,0x8B,0x10,0x83,0xC1,0x3C};
inline constexpr NativeFunction<void(NFSMW_THISCALL*)(void*, float)> Steer{SteeringAddress};
}
