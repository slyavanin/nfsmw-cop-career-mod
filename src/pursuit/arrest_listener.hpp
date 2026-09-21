#pragma once

#include "world/world_vehicle_ref.hpp"
#include <cstdint>

namespace cpa
{
struct PoliceArrestEvent
{
    WorldVehicleRef target;
    char displayName[192]{};
    float heat = 0.0f;
    std::uint32_t awardedExperience = 0;
    std::uint8_t completedMilestones = 0;
};

// Presentation of a confirmed, rewarded player arrest; never performs the arrest.
struct IPoliceArrestListener
{
    virtual ~IPoliceArrestListener() = default;
    virtual void OnPoliceArrestRecorded(const PoliceArrestEvent& event) = 0;
};
} // namespace cpa
