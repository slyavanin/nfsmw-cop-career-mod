#include "campaign/police_fleet.hpp"
#include "campaign/police_campaign.hpp"

namespace cpa
{
namespace
{
constexpr std::array<PoliceFleetVehicle, kPoliceFleetVehicleCount> kPoliceFleet{
    {
        // FindFEPresetCar searches the frontend preset name, not the vehicle's
        // internal model name.  Rework IV exposes the police models through these
        // challenge-series presets in GLOBALB.BUN.
        {"CS_CAR_22", "patrol cruiser", 16, "Ford patrol cruiser", L"Патрульный Ford"},
        {
            "CS_CAR_COPGTO",
            "state interceptor",
            12,
            "Pontiac GTO police interceptor",
            L"Полицейский перехватчик Pontiac GTO"
        },
        {
            "COP_CROSS",
            "undercover interceptor",
            8,
            "Chevrolet Corvette undercover interceptor",
            L"Скрытый перехватчик Chevrolet Corvette"
        },
        {
            "CS_CAR_HENCH",
            "federal response unit",
            4,
            "Chevrolet Corvette federal response unit",
            L"Федеральный Chevrolet Corvette"
        },
    }
};
} // namespace

const std::array<PoliceFleetVehicle, kPoliceFleetVehicleCount>& PoliceFleetProgression::Vehicles()
{
    return kPoliceFleet;
}

bool PoliceFleetProgression::IsValidCareerBin(std::uint8_t currentBin)
{
    return currentBin >= 1 && currentBin <= PoliceCampaignFirstBin;
}

bool PoliceFleetProgression::IsUnlocked(std::uint8_t currentBin, const PoliceFleetVehicle& vehicle)
{
    return IsValidCareerBin(currentBin) && currentBin <= vehicle.unlockAtBin;
}

std::size_t PoliceFleetProgression::UnlockedVehicleCount(std::uint8_t currentBin)
{
    std::size_t count = 0;
    for (const auto& vehicle : Vehicles())
    {
        if (IsUnlocked(currentBin, vehicle))
        {
            ++count;
        }
    }
    return count;
}

std::uint8_t PoliceFleetProgression::UnlockedVehicleMask(std::uint8_t currentBin)
{
    std::uint8_t mask = 0u;
    for (std::size_t index = 0u; index < Vehicles().size(); ++index)
    {
        if (IsUnlocked(currentBin, Vehicles()[index]))
        {
            mask |= static_cast<std::uint8_t>(1u << index);
        }
    }
    return mask;
}

std::uint8_t PoliceFleetProgression::NewlyUnlockedVehicleMask(std::uint8_t previousBin, std::uint8_t currentBin)
{
    return static_cast<std::uint8_t>(UnlockedVehicleMask(currentBin) & ~UnlockedVehicleMask(previousBin));
}
} // namespace cpa
