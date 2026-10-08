#pragma once

#include "platform/native_function.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/types.hpp"
#include "platform/mw05/vehicle_customization.hpp"

namespace cpa::nfs::vehicle_customization::functions
{
inline constexpr NativeFunction<void(CPA_THISCALL*)(native::Ride*, int, int, int, int)>
    InitializeRide{game::mw05::VehicleCustomization::InitRide};
inline constexpr NativeFunction<void(CPA_THISCALL*)(native::Ride*)>
    RandomizeParts{game::mw05::VehicleCustomization::RandomParts};
inline constexpr NativeFunction<void(CPA_THISCALL*)(native::Ride*)>
    RandomizePaint{game::mw05::VehicleCustomization::RandomPaint};
inline constexpr NativeFunction<const native::CarPart*(CPA_THISCALL*)(const native::Ride*, unsigned)>
    GetRidePart{game::mw05::VehicleCustomization::GetRidePart};
inline constexpr NativeFunction<void(CPA_THISCALL*)(native::FECustomizationRecord*)>
    ConstructCustomization{game::mw05::VehicleCustomization::ConstructCustomization};
inline constexpr NativeFunction<void(CPA_THISCALL*)(native::FECustomizationRecord*, const native::Ride*)>
    WriteRide{game::mw05::VehicleCustomization::WriteRide};
inline constexpr NativeFunction<int(CPA_THISCALL*)(void*, std::uint32_t)>
    FindCarType{game::mw05::VehicleCustomization::FindCarType};
} // namespace cpa::nfs::vehicle_customization::functions
