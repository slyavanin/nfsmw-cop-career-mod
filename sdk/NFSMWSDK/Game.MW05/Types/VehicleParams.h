#pragma once

#include <NFSMWSDK/Core/Vector3.h>
#include <NFSMWSDK/Game.MW05/Constants.h>
#include <NFSMWSDK/Game.MW05/Layouts.h>
#include <NFSMWSDK/Game.MW05/Types.h>
#include <NFSMWSDK/Game.MW05/Types/VehiclePerformance.h>

#include <cstdint>

namespace NFSMWSDK::MW05
{
struct SimParam
{
    std::uint32_t type = 0;
    std::uint32_t name = vehicle_parameter::Name;
    void* data = nullptr;
    std::uint32_t padding = 0;
};

struct VehicleParams
{
    SimParam base{};
    int driverClass = vehicle_parameter::RacerDriverClass;
    std::uint32_t key = 0;
    const Vector3* direction = nullptr;
    const Vector3* position = nullptr;
    FECustomizationRecord* customization = nullptr;
    void* cache = nullptr;
    const VehiclePerformance* performance = nullptr;
    // SnapToGround | CalcPerformance; NOT pre-spooled.
    std::uint32_t flags = vehicle_parameter::SnapToGroundAndCalculatePerformance;
};

static_assert(sizeof(SimParam) == layout::SimParamSize);
static_assert(sizeof(VehicleParams) == layout::VehicleParamsSize);
} // namespace NFSMWSDK::MW05
