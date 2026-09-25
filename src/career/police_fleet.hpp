#pragma once

#include "career/police_campaign.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cpa
{
inline constexpr std::size_t kPoliceFleetVehicleCount = 10;
static_assert(kPoliceFleetVehicleCount <= 16, "Fleet notifications use a 16-bit mask");

// unlockAtBin is resolved from the configured XP rank at startup.
struct PoliceFleetVehicle final
{
    const char* modelName = nullptr;
    const char* assignmentName = nullptr;
    std::uint8_t unlockAtBin = PoliceCampaignFirstBin;
    const char* displayName = nullptr;
    const wchar_t* russianDisplayName = nullptr;
};

struct PoliceFleetConfiguration final
{
    struct Vehicle
    {
        std::array<char, 64> modelName{};
        std::array<char, 128> displayName{};
        std::array<wchar_t, 128> russianDisplayName{};
        std::uint8_t rankIndex = 0;
    };

    struct Preset
    {
        std::string name;
        std::array<std::string, kPoliceFleetVehicleCount> models{};
    };

    std::string activePreset = "Stock";
    std::vector<Preset> presets;
    bool valid = true;
    std::array<Vehicle, kPoliceFleetVehicleCount> vehicles{};
};

class PoliceFleetProgression final
{
public:
    PoliceFleetProgression();
    PoliceFleetProgression(const PoliceFleetProgression&) = delete;
    PoliceFleetProgression& operator=(const PoliceFleetProgression&) = delete;

    static PoliceFleetConfiguration DefaultConfiguration();
    static bool Configure(const PoliceFleetConfiguration& configuration);
    static const std::array<PoliceFleetVehicle, kPoliceFleetVehicleCount>& Vehicles();
    static bool IsConfigured();
    static const std::vector<PoliceFleetConfiguration::Preset>& Presets();
    static std::uint16_t AvailableVehicleMask();
    static std::size_t AvailableVehicleCount();
    static bool IsValidCareerBin(std::uint8_t currentBin);
    static bool IsUnlocked(std::uint8_t currentBin, const PoliceFleetVehicle& vehicle);
    static std::size_t UnlockedVehicleCount(std::uint8_t currentBin);
    static std::uint16_t UnlockedVehicleMask(std::uint8_t currentBin);
    static std::uint16_t NewlyUnlockedVehicleMask(std::uint8_t previousBin, std::uint8_t currentBin);

private:
    static PoliceFleetProgression& Instance();
    PoliceFleetConfiguration m_configuration{};
    std::array<PoliceFleetVehicle, kPoliceFleetVehicleCount> m_vehicles;
};
} // namespace cpa
