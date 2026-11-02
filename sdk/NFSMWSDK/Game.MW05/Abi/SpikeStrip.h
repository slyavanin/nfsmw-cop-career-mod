#pragma once

#include <NFSMWSDK/Core/Vector3.h>
#include <NFSMWSDK/Core/CallingConventions.h>
#include <NFSMWSDK/Core/NativeFunction.h>

namespace NFSMWSDK::MW05::abi::spike_strip
{
// speed.exe SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// Roadblock callsite 43E545..43E69B: factory(name, attribute key), then
// IDeployable::Deploy(matrix, snapToGround). Interface is primary object + E4.
inline constexpr std::uint8_t CreateSignature[] = {0x8B,0x44,0x24,0x08,0x8B,0x4C,0x24,0x04,0x50,0x51};
inline constexpr std::uint8_t DeploySignature[] = {0x81,0xEC,0xAC,0x00,0x00,0x00,0x53,0x55,0x56,0x8B,0xD9};
inline constexpr std::uint8_t RetractSignature[] = {0x56,0x57,0x8B,0xF9,0x8B,0x87,0x50,0xFF,0xFF,0xFF};
inline constexpr std::uint8_t DestroySignature[] = {0x81,0xE9,0xE4,0x00,0x00,0x00,0xE9,0x15,0x3B,0x00,0x00};
inline constexpr std::uint8_t GroundSignature[] = {0x81,0xEC,0x88,0x00,0x00,0x00,0x53};
inline constexpr std::uint8_t MatrixSignature[] = {0x83,0xEC,0x50,0x8B,0x44,0x24,0x5C,0x85,0xC0};
struct Deployable;
struct alignas(16) Matrix { float values[16]{}; };
struct GroundQuery { std::uint32_t surface = 0; std::uint32_t mask = 3; };
inline constexpr std::uintptr_t CreateAddress = 0x006816A0;
inline constexpr std::uintptr_t DeployAddress = 0x006776C0;
inline constexpr std::uintptr_t RetractAddress = 0x0066B3B0;
inline constexpr std::uintptr_t DestroyAddress = 0x0067BC10;
inline constexpr std::uintptr_t GroundAddress = 0x00789870;
inline constexpr std::uintptr_t MatrixAddress = 0x006F1220;
// Deploy uses this same ICollisionBody (+94) dimension query at 677726.
inline constexpr std::uintptr_t DimensionsAddress = 0x00672630;
inline constexpr std::uint8_t DimensionsSignature[] = {0x51,0x8B,0x41,0xA0,0x83,0xC1,0xA0,0xFF,0x50,0x40};
inline constexpr std::size_t CollisionBodyOffset = 0x94;
inline constexpr std::uintptr_t Vtable = 0x008A9D80;
inline constexpr std::size_t InterfaceOffset = 0xE4;
// 6FC693 registers the primary object; 6F6610 unregisters it. Entries are
// (object, live flag), 8 bytes each. 6F5F80 drains them at world teardown.
inline constexpr std::uintptr_t EntityManager = 0x00989270;
inline constexpr std::size_t Entities = 0x47D4;
inline constexpr std::size_t EntityCount = 0x47DC;
inline constexpr std::uintptr_t RegisterEntityAddress = 0x006FC693;
inline constexpr std::uint8_t RegisterEntitySignature[] = {
    0x8B,0xCE,0x51,0xB9,0x70,0x92,0x98,0x00,0xC6,0x44,0x24,0x20,0x03,
    0x88,0x5E,0x48,0xE8,0x08,0x9F,0xFF,0xFF
};
inline constexpr std::uintptr_t DrainEntitiesAddress = 0x006F5F80;
inline constexpr std::uint8_t DrainEntitiesSignature[] = {
    0x53,0x56,0x57,0x8B,0xF1,0xE8,0x46,0xFF,0xFF,0xFF,
    0x8B,0x86,0xDC,0x47,0x00,0x00,0x8B,0x8E,0xD4,0x47,0x00,0x00
};
inline constexpr NativeFunction<Deployable*(NFSMW_CDECL*)(const char*, std::uint32_t)>
    Create{CreateAddress};
inline constexpr NativeFunction<bool(NFSMW_THISCALL*)(Deployable*, const Matrix*, bool)>
    Deploy{DeployAddress};
inline constexpr NativeFunction<void(NFSMW_THISCALL*)(Deployable*)> Retract{RetractAddress};
inline constexpr NativeFunction<void*(NFSMW_THISCALL*)(Deployable*, unsigned)> Destroy{DestroyAddress};
inline constexpr NativeFunction<bool(NFSMW_THISCALL*)(GroundQuery*, const Vector3*, float*, Vector3*)>
    FindGround{GroundAddress};
inline constexpr NativeFunction<Matrix*(NFSMW_CDECL*)(Matrix*, const Vector3*, const Vector3*)>
    MakeMatrix{MatrixAddress};
inline constexpr NativeFunction<void(NFSMW_THISCALL*)(void*, Vector3*)>
    GetDimensions{DimensionsAddress};
} // namespace NFSMWSDK::MW05::abi::spike_strip
