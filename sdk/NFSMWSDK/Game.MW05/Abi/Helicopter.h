#pragma once
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
// speed.exe SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.
// AIVehicleHelicopter constructor 0x43B340 registers IAIHelicopter with this key.
inline constexpr std::uintptr_t HelicopterInterfaceHandle = 0x00404060u;
}
