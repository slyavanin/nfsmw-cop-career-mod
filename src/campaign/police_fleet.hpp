#pragma once

#include "campaign/police_campaign.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace cpa {

inline constexpr std::size_t kPoliceFleetVehicleCount = 4;

// A service vehicle becomes purchasable when CurrentBin reaches unlockAtBin. Most
// Wanted counts down from Blacklist #15 (bin 16) to Razor (bin 1), so smaller
// values represent later campaign progress.
struct PoliceFleetVehicle final {
    const char* presetName = nullptr;
    const char* assignmentName = nullptr;
    std::uint8_t unlockAtBin = PoliceCampaignFirstBin;
    const char* displayName = nullptr;
    const wchar_t* russianDisplayName = nullptr;
};

class PoliceFleetProgression final {
public:
    static const std::array<PoliceFleetVehicle, kPoliceFleetVehicleCount>& Vehicles();
    static bool IsValidCareerBin(std::uint8_t currentBin);
    static bool IsUnlocked(
        std::uint8_t currentBin,
        const PoliceFleetVehicle& vehicle);
    static std::size_t UnlockedVehicleCount(
        std::uint8_t currentBin);
    static std::uint8_t UnlockedVehicleMask(
        std::uint8_t currentBin);
    static std::uint8_t NewlyUnlockedVehicleMask(
        std::uint8_t previousBin,
        std::uint8_t currentBin);
};

}  // namespace cpa
