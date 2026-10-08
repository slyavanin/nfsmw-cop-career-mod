#include "career/police_fleet.hpp"
#include "game/game.hpp"
#include "career/police_campaign.hpp"
#include "career/police_career.hpp"
#include <cstring>
#include <cwchar>
#include <cctype>
#include <algorithm>

namespace cpa
{
namespace
{
constexpr std::array<PoliceFleetVehicle, kPoliceFleetVehicleCount> kDefaultPoliceFleet{
    {
        {"cs_viper_copmidsize", "service vehicle", 16, "Patrol sedan", L"Патрульный седан"},
        {"cs_gto_copgto", "service vehicle", 12, "Pontiac GTO police interceptor", L"Полицейский Pontiac GTO"},
        {"", "service vehicle", 7, "Cross Corvette", L"Corvette Кросса"},
        {"cs_c6_copsporthench", "service vehicle", 9, "Federal Corvette", L"Федеральный Corvette"},
        {"", "service vehicle", 15, "Patrol sedan INT", L"Патрульный седан INT"},
        {"", "service vehicle", 14, "Undercover patrol sedan", L"Патрульный седан под прикрытием"},
        {"", "service vehicle", 13, "Light Rhino", L"Лёгкий Rhino"},
        {"cs_mustang_copsuv", "service vehicle", 11, "Rhino", L"Rhino"},
        {"", "service vehicle", 10, "Undercover Pontiac GTO", L"Pontiac GTO под прикрытием"},
        {"", "service vehicle", 8, "Undercover Corvette", L"Corvette под прикрытием"},
    }
};
} // namespace

PoliceFleetProgression::PoliceFleetProgression() :
    m_vehicles(kDefaultPoliceFleet)
{
}

PoliceFleetConfiguration PoliceFleetProgression::GetDefaultConfiguration()
{
    PoliceFleetConfiguration result{};
    for (std::size_t i = 0; i < kDefaultPoliceFleet.size(); ++i)
    {
        auto& vehicle = result.vehicles[i];
        std::strncpy(vehicle.modelName.data(), kDefaultPoliceFleet[i].modelName, vehicle.modelName.size() - 1);
        std::strncpy(vehicle.displayName.data(), kDefaultPoliceFleet[i].displayName, vehicle.displayName.size() - 1);
        std::wcsncpy(
            vehicle.russianDisplayName.data(),
            kDefaultPoliceFleet[i].russianDisplayName,
            vehicle.russianDisplayName.size() - 1
        );
        vehicle.rankIndex = static_cast<std::uint8_t>(16 - kDefaultPoliceFleet[i].unlockAtBin);
    }
    PoliceFleetConfiguration::Preset stock;
    stock.name = "Stock";
    for (std::size_t i = 0; i < result.vehicles.size(); ++i)
        stock.models[i] = result.vehicles[i].modelName.data();
    auto finest = stock;
    finest.name = "RockportFinest";
    finest.models[2] = "cs_c6_copsport";
    finest.models[5] = "cs_viper_copghost";
    finest.models[6] = "cs_mustang_copsuvl";
    finest.models[8] = "cs_gto_copgtoghost";
    finest.models[9] = "cs_c6_copsportghost";
    result.presets = {stock, finest};
    return result;
}

bool PoliceFleetProgression::Configure(const PoliceFleetConfiguration& input)
{
    auto configuration = input;
    GetInstance().m_configuration.valid = false;
    if (!configuration.presets.empty())
    {
        const auto selected = std::find_if(
            configuration.presets.begin(),
            configuration.presets.end(),
            [&](const auto& preset)
            {
                return preset.name == configuration.activePreset;
            }
        );
        if (selected == configuration.presets.end())
            return false;
        for (std::size_t i = 0; i < selected->models.size(); ++i)
        {
            auto& model = configuration.vehicles[i].modelName;
            if (selected->models[i].size() >= model.size())
                return false;
            model.fill(0);
            std::strcpy(model.data(), selected->models[i].c_str());
        }
    }
    // Slot identities are persisted as bits in the sidecar. Keep their order,
    // and retain an immediately available starter vehicle in slot zero.
    if (!configuration.valid || configuration.vehicles[0].rankIndex != 0 || !configuration.vehicles[0].modelName[0])
    {
        GetInstance().m_configuration.valid = false;
        return false;
    }
    for (std::size_t i = 0; i < configuration.vehicles.size(); ++i)
    {
        const auto& vehicle = configuration.vehicles[i];
        if (vehicle.rankIndex >= PoliceCareerProgression::GetRanks().size() || vehicle.modelName.back() || !vehicle.
            displayName[0] || vehicle.displayName.back() || !vehicle.russianDisplayName[0] || vehicle.russianDisplayName
            .back())
        {
            return false;
        }
        for (const char* p = vehicle.modelName.data(); *p; ++p)
        {
            if (!std::isalnum(static_cast<unsigned char>(*p)) && *p != '_')
            {
                return false;
            }
        }
        for (std::size_t j = 0; j < i; ++j)
        {
            const auto& other = configuration.vehicles[j].modelName;
            bool equal = true;
            for (std::size_t k = 0; k < vehicle.modelName.size(); ++k)
            {
                if (std::tolower(static_cast<unsigned char>(vehicle.modelName[k])) != std::tolower(
                        static_cast<unsigned char>(other[k])
                    ))
                {
                    equal = false;
                    break;
                }
                if (!vehicle.modelName[k])
                {
                    break;
                }
            }
            if (equal && vehicle.modelName[0])
            {
                return false;
            }
        }
    }
    for (const auto& preset : configuration.presets)
    {
        if (preset.name.empty() || preset.models[0] != "cs_viper_copmidsize")
            return false;
        for (std::size_t i = 0; i < preset.models.size(); ++i)
        {
            const auto& model = preset.models[i];
            if (model.size() >= 64)
                return false;
            for (const unsigned char ch : model)
                if (!std::isalnum(ch) && ch != '_')
                    return false;
            if (model.empty())
                continue;
            for (const auto& other : configuration.presets)
                for (std::size_t j = 0; j < other.models.size(); ++j)
                    if (i != j && model == other.models[j])
                        return false;
        }
    }
    auto& storage = GetInstance().m_configuration;
    storage = configuration;
    for (std::size_t i = 0; i < GetInstance().m_vehicles.size(); ++i)
    {
        const auto& vehicle = storage.vehicles[i];
        GetInstance().m_vehicles[i].modelName = vehicle.modelName.data();
        GetInstance().m_vehicles[i].displayName = vehicle.displayName.data();
        GetInstance().m_vehicles[i].russianDisplayName = vehicle.russianDisplayName.data();
        GetInstance().m_vehicles[i].unlockAtBin = PoliceCareerProgression::GetRanks()[vehicle.rankIndex].entryBin;
    }
    return true;
}

const std::array<PoliceFleetVehicle, kPoliceFleetVehicleCount>& PoliceFleetProgression::GetVehicles()
{
    return GetInstance().m_vehicles;
}

bool PoliceFleetProgression::IsConfigured()
{
    return GetInstance().m_configuration.valid;
}

const std::vector<PoliceFleetConfiguration::Preset>& PoliceFleetProgression::GetPresets()
{
    return GetInstance().m_configuration.presets;
}

std::uint16_t PoliceFleetProgression::GetAvailableVehicleMask()
{
    std::uint16_t mask = 0;
    for (std::size_t i = 0; i < GetVehicles().size(); ++i)
        if (GetVehicles()[i].modelName && GetVehicles()[i].modelName[0])
            mask |= 1u << i;
    return mask;
}

std::size_t PoliceFleetProgression::GetAvailableVehicleCount()
{
    std::size_t count = 0;
    for (const auto& vehicle : GetVehicles())
        if (vehicle.modelName && vehicle.modelName[0])
            ++count;
    return count;
}

bool PoliceFleetProgression::IsValidCareerBin(std::uint8_t currentBin)
{
    return currentBin >= 1 && currentBin <= PoliceCampaignFirstBin;
}

bool PoliceFleetProgression::IsUnlocked(std::uint8_t currentBin, const PoliceFleetVehicle& vehicle)
{
    return vehicle.modelName && vehicle.modelName[0] && IsValidCareerBin(currentBin) && currentBin <= vehicle.
           unlockAtBin;
}

std::size_t PoliceFleetProgression::GetUnlockedVehicleCount(std::uint8_t currentBin)
{
    std::size_t count = 0;
    for (const auto& vehicle : GetVehicles())
    {
        if (IsUnlocked(currentBin, vehicle))
        {
            ++count;
        }
    }
    return count;
}

std::uint16_t PoliceFleetProgression::GetUnlockedVehicleMask(std::uint8_t currentBin)
{
    std::uint16_t mask = 0u;
    for (std::size_t index = 0u; index < GetVehicles().size(); ++index)
    {
        if (IsUnlocked(currentBin, GetVehicles()[index]))
        {
            mask |= static_cast<std::uint16_t>(1u << index);
        }
    }
    return mask;
}

std::uint16_t PoliceFleetProgression::GetNewlyUnlockedVehicleMask(std::uint8_t previousBin, std::uint8_t currentBin)
{
    return static_cast<std::uint16_t>(GetUnlockedVehicleMask(currentBin) & ~GetUnlockedVehicleMask(previousBin));
}

PoliceFleetProgression& PoliceFleetProgression::GetInstance()
{
    return *g_pGame->pCareer->pFleet;
}
} // namespace cpa
