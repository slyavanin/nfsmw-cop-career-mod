#include "game/settings.hpp"
#include "game/game.hpp"
#include "career/police_career.hpp"
#include "career/police_fleet.hpp"
#include <cstring>
#include <cwchar>
#include <cstdio>
#include <algorithm>
#include <limits>

#include <cstddef>
#include "game/settings_constants.hpp"

#include <cmath>

namespace cpa
{
namespace
{
constexpr const char* kPluginIni = "SCRIPTS\\CopPlayerAlly.ini";
constexpr const char* kReworkExtrasIni = "SCRIPTS\\ReworkExtrasSettings.ini";
constexpr float kPi = 3.14159265358979323846f;
} // namespace

int SettingsLoader::ParseVirtualKey(const char* text, int fallback)
{
    if (!text)
    {
        return fallback;
    }
    while (*text == ' ' || *text == '\t')
    {
        ++text;
    }

    if (text[0] && !text[1])
    {
        char value = text[0];
        if (value >= 'a' && value <= 'z')
        {
            value -= 'a' - 'A';
        }
        if ((value >= '0' && value <= '9') || (value >= 'A' && value <= 'Z'))
        {
            return value;
        }
    }

    if ((text[0] == 'F' || text[0] == 'f') && text[1] >= '1' && text[1] <= '9')
    {
        int number = text[1] - '0';
        if (text[2] >= '0' && text[2] <= '9')
        {
            number = number * settings_constant::DecimalRadix + text[2] - '0';
        }
        if (number >= 1 && number <= settings_constant::MaximumFunctionKeyNumber)
        {
            return VK_F1 + number - 1;
        }
    }

    constexpr char kNumpadPrefix[] = "NUMPAD";
    bool isNumpad = true;
    for (unsigned index = 0; index < sizeof(kNumpadPrefix) - 1; ++index)
    {
        char value = text[index];
        if (value >= 'a' && value <= 'z')
        {
            value -= 'a' - 'A';
        }
        if (!value || value != kNumpadPrefix[index])
        {
            isNumpad = false;
        }
    }
    if (isNumpad && text[sizeof(kNumpadPrefix) - 1] >= '0' && text[sizeof(kNumpadPrefix) - 1] <= '9' && !text[sizeof (
            kNumpadPrefix)])
    {
        return VK_NUMPAD0 + text[sizeof(kNumpadPrefix) - 1] - '0';
    }

    if (lstrcmpiA(text, "SPACE") == 0)
    {
        return VK_SPACE;
    }
    if (lstrcmpiA(text, "SHIFT") == 0)
    {
        return VK_SHIFT;
    }
    if (lstrcmpiA(text, "CTRL") == 0)
    {
        return VK_CONTROL;
    }
    if (lstrcmpiA(text, "ALT") == 0)
    {
        return VK_MENU;
    }
    if (lstrcmpiA(text, "TAB") == 0)
    {
        return VK_TAB;
    }

    int base = settings_constant::DecimalRadix;
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
    {
        base = settings_constant::HexadecimalRadix;
        text += settings_constant::HexadecimalPrefixLength;
    }

    int parsedValue = 0;
    bool parsed = false;
    for (; *text; ++text)
    {
        int digit = -1;
        if (*text >= '0' && *text <= '9')
        {
            digit = *text - '0';
        }
        else if (base == settings_constant::HexadecimalRadix && *text >= 'a' && *text <= 'f')
        {
            digit = *text - 'a' + settings_constant::DecimalRadix;
        }
        else if (base == settings_constant::HexadecimalRadix && *text >= 'A' && *text <= 'F')
        {
            digit = *text - 'A' + settings_constant::DecimalRadix;
        }
        else if (*text == ' ' || *text == '\t')
        {
            break;
        }
        else
        {
            return fallback;
        }
        parsedValue = parsedValue * base + digit;
        parsed = true;
    }

    return parsed && parsedValue > 0 && parsedValue <= settings_constant::MaximumVirtualKey ? parsedValue : fallback;
}

Settings SettingsLoader::Load()
{
    Settings settings{};
    char casesFile[MAX_PATH]{};
    const auto casesLength = GetFullPathNameA(
        "SCRIPTS\\CopPlayerAlly\\Config\\PoliceCareer\\Cases.ini",
        MAX_PATH,
        casesFile,
        nullptr
    );
    if (casesLength && casesLength < MAX_PATH)
    {
        for (const auto& definition : PoliceCampaignDirector::Cases())
        {
            auto value = PoliceCampaignDirector::MilestoneRequirements(definition.nActiveBin);
            const auto read = [&](const char* key, unsigned fallback, unsigned low, unsigned high)
            {
                return std::clamp(
                    static_cast<unsigned>(GetPrivateProfileIntA(definition.szSuspectId, key, fallback, casesFile)),
                    low,
                    high
                );
            };
            value.caseExperience = read("CaseXP", value.caseExperience, 0u, 100000000u);
            value.requiredMilestones = static_cast<std::uint8_t>(read(
                "RequiredMilestones",
                value.requiredMilestones,
                1u,
                5u
            ));
            value.quickArrests = static_cast<std::uint16_t>(read("QuickArrests", value.quickArrests, 1u, 65535u));
            value.maximumSeconds = static_cast<float>(read(
                "QuickArrestSeconds",
                static_cast<unsigned>(value.maximumSeconds),
                1u,
                3600u
            ));
            value.arrests = static_cast<std::uint16_t>(read("PatrolArrests", value.arrests, 1u, 65535u));
            value.minimumHeat = static_cast<float>(read(
                "MinimumHeat",
                static_cast<unsigned>(value.minimumHeat),
                1u,
                10u
            ));
            value.cleanSeconds = static_cast<float>(read(
                "CleanArrestSeconds",
                static_cast<unsigned>(value.cleanSeconds),
                0u,
                3600u
            ));
            PoliceCampaignDirector::ConfigureCase(definition.nActiveBin, value);
        }
    }
    char objectivesFile[MAX_PATH]{};
    const DWORD objectivesPathLength = GetFullPathNameA(
        "SCRIPTS\\CopPlayerAlly\\Config\\PoliceCareer\\Objectives.ini",
        MAX_PATH,
        objectivesFile,
        nullptr
    );
    if (objectivesPathLength && objectivesPathLength < MAX_PATH)
    {
        const auto readObjective = [&](const char* section, PoliceObjectiveSettings& objective)
        {
            char value[64]{};
            GetPrivateProfileStringA(section, "Rules", "", value, sizeof(value), objectivesFile);
            if (lstrcmpiA(value, "Native") == 0)
            {
                objective.nativeRules = true;
            }
            else if (lstrcmpiA(value, "Arrests") == 0)
            {
                objective.nativeRules = false;
            }

            const DWORD length = GetPrivateProfileStringA(
                section,
                "RequiredArrests",
                "",
                value,
                sizeof(value),
                objectivesFile
            );
            if (!length || length >= sizeof(value) - 1)
            {
                return;
            }
            int count = 0;
            for (const char* digit = value; *digit; ++digit)
            {
                if (*digit < '0' || *digit > '9' || count > (std::numeric_limits<int>::max() - (*digit - '0')) / 10)
                {
                    return;
                }
                count = count * 10 + (*digit - '0');
            }
            objective.requiredArrests = count;
        };
        constexpr const char* sections[] = {
            "Sprint",
            "Circuit",
            "Drag",
            "Knockout",
            "Tollbooth",
            "Speedtrap",
            "Checkpoint",
            "CashGrab",
            "Challenge",
            "JumpToSpeedtrap",
            "JumpToMilestone"
        };
        static_assert(
            sizeof(sections) / sizeof(sections[0]) == std::tuple_size<decltype(settings.objectives.modes)>::value
        );
        for (std::size_t i = 0; i < settings.objectives.modes.size(); ++i)
        {
            readObjective(sections[i], settings.objectives.modes[i]);
        }
        readObjective("Boss", settings.objectives.boss);
        readObjective("NativeOther", settings.objectives.other);
    }
    settings.general.enabled = GetPrivateProfileIntA("CopPlayerAlly", "Enabled", 1, kPluginIni) != 0;
    settings.general.debugLog = GetPrivateProfileIntA("CopPlayerAlly", "DebugLog", 0, kPluginIni) != 0;
    settings.general.ignoreTrackBarriers = GetPrivateProfileIntA(
                                               "CopPlayerAlly",
                                               "IgnoreTrackBarriers",
                                               1,
                                               kPluginIni
                                           ) != 0;
    settings.general.showTargetInfo = GetPrivateProfileIntA("CopPlayerAlly", "ShowTargetInfo", 1, kPluginIni) != 0;
    settings.general.debugTargetOverlay = GetPrivateProfileIntA(
                                              "CopPlayerAlly",
                                              "DebugTargetOverlay",
                                              1,
                                              kPluginIni
                                          ) != 0;

    const int retargetInterval = GetPrivateProfileIntA(
        "CopPlayerAlly",
        "RetargetIntervalMs",
        settings_constant::DefaultRetargetIntervalMs,
        kPluginIni
    );
    settings.general.retargetIntervalMs = static_cast<DWORD>(
        retargetInterval < settings_constant::MinimumRetargetIntervalMs
            ? settings_constant::MinimumRetargetIntervalMs
            : retargetInterval);

    settings.speedDetection.pursuitKey = ReadVirtualKey("SpeedDetection", "PursuitKey", "H");
    const int speedLimitKph = GetPrivateProfileIntA(
        "SpeedDetection",
        "SpeedLimitKph",
        settings_constant::DefaultSpeedLimitKph,
        kPluginIni
    );
    settings.speedDetection.speedLimitMetersPerSecond =
    (speedLimitKph < 1 ? 1 : speedLimitKph) / settings_constant::KilometersPerHourPerMeterPerSecond;

    const int rangeMeters = GetPrivateProfileIntA(
        "SpeedDetection",
        "RangeMeters",
        settings_constant::DefaultDetectionRangeMeters,
        kPluginIni
    );
    settings.speedDetection.rangeMeters = static_cast<float>(
        rangeMeters < settings_constant::MinimumDetectionRangeMeters
            ? settings_constant::MinimumDetectionRangeMeters
            : rangeMeters);

    int fieldOfViewDegrees = GetPrivateProfileIntA(
        "SpeedDetection",
        "FieldOfViewDegrees",
        settings_constant::DefaultFieldOfViewDegrees,
        kPluginIni
    );
    if (fieldOfViewDegrees < settings_constant::MinimumFieldOfViewDegrees)
    {
        fieldOfViewDegrees = settings_constant::MinimumFieldOfViewDegrees;
    }
    if (fieldOfViewDegrees > settings_constant::MaximumFieldOfViewDegrees)
    {
        fieldOfViewDegrees = settings_constant::MaximumFieldOfViewDegrees;
    }
    settings.speedDetection.fieldOfViewCosine = std::cos(
        fieldOfViewDegrees * 0.5f * kPi / settings_constant::DegreesPerHalfTurn
    );

    const int confirmationMs = GetPrivateProfileIntA(
        "SpeedDetection",
        "ConfirmationMs",
        settings_constant::DefaultConfirmationMs,
        kPluginIni
    );
    settings.speedDetection.confirmationMs = static_cast<DWORD>(confirmationMs < 0 ? 0 : confirmationMs);

    const int cooldownMs = GetPrivateProfileIntA(
        "SpeedDetection",
        "RequestCooldownMs",
        settings_constant::DefaultRequestCooldownMs,
        kPluginIni
    );
    settings.speedDetection.requestCooldownMs = static_cast<DWORD>(
        cooldownMs < settings_constant::MinimumRequestCooldownMs
            ? settings_constant::MinimumRequestCooldownMs
            : cooldownMs);

    settings.siren.enabled = GetPrivateProfileIntA("PoliceSiren", "Enabled", 1, kPluginIni) != 0;
    const int sirenState = GetPrivateProfileIntA("PoliceSiren", "ActiveState", 1, kPluginIni);
    settings.siren.activeState = sirenState < 0 || sirenState > settings_constant::MaximumSirenState ? 1 : sirenState;
    settings.siren.followGameCarVolume = GetPrivateProfileIntA(
                                             "PoliceSiren",
                                             "FollowGameCarVolume",
                                             1,
                                             kPluginIni
                                         ) != 0;
    const int sirenVolume = GetPrivateProfileIntA(
        "PoliceSiren",
        "Volume",
        settings_constant::DefaultSirenVolumePercent,
        kPluginIni
    );
    settings.siren.volumePercent = sirenVolume < 0
                                       ? 0
                                       : (sirenVolume > settings_constant::MaximumVolumePercent
                                              ? settings_constant::MaximumVolumePercent
                                              : sirenVolume);

    settings.bullhorn.enabled = GetPrivateProfileIntA("PoliceBullhorn", "Enabled", 1, kPluginIni) != 0;
    const int bullhornRange = GetPrivateProfileIntA(
        "PoliceBullhorn",
        "RangeMeters",
        settings_constant::DefaultBullhornRangeMeters,
        kPluginIni
    );
    settings.bullhorn.rangeMeters = static_cast<float>(bullhornRange < settings_constant::MinimumBullhornRangeMeters
                                                           ? settings_constant::MinimumBullhornRangeMeters
                                                           : bullhornRange);
    const int bullhornInitialDelay = GetPrivateProfileIntA(
        "PoliceBullhorn",
        "InitialDelayMs",
        settings_constant::DefaultBullhornInitialDelayMs,
        kPluginIni
    );
    settings.bullhorn.initialDelayMs = static_cast<DWORD>(bullhornInitialDelay < 0 ? 0 : bullhornInitialDelay);
    const int bullhornRepeatInterval = GetPrivateProfileIntA(
        "PoliceBullhorn",
        "RepeatIntervalMs",
        settings_constant::DefaultBullhornRepeatIntervalMs,
        kPluginIni
    );
    settings.bullhorn.repeatIntervalMs = static_cast<DWORD>(bullhornRepeatInterval <
                                                            settings_constant::MinimumBullhornRepeatIntervalMs
                                                                ? settings_constant::MinimumBullhornRepeatIntervalMs
                                                                : bullhornRepeatInterval);

    settings.targetSelection.nextTargetKey = ReadVirtualKey("TargetSelection", "NextTargetKey", "TAB");

    const auto clampHeatLevel = [](int value, int fallback)
    {
        if (value < 1)
        {
            return fallback;
        }
        return value > settings_constant::MaximumHeatLevel ? settings_constant::MaximumHeatLevel : value;
    };
    settings.racerHeat.freeroamMinimumLevel = clampHeatLevel(
        GetPrivateProfileIntA(
            "RacerHeat",
            "FreeroamMinimumLevel",
            settings_constant::DefaultMinimumHeatLevel,
            kPluginIni
        ),
        settings_constant::DefaultMinimumHeatLevel
    );
    settings.racerHeat.raceMinimumLevel = clampHeatLevel(
        GetPrivateProfileIntA("RacerHeat", "RaceMinimumLevel", settings_constant::DefaultMinimumHeatLevel, kPluginIni),
        settings_constant::DefaultMinimumHeatLevel
    );
    settings.racerHeat.fallbackMaximumLevel = clampHeatLevel(
        GetPrivateProfileIntA(
            "RacerHeat",
            "FallbackMaximumLevel",
            settings_constant::DefaultMaximumHeatLevel,
            kPluginIni
        ),
        settings_constant::DefaultMaximumHeatLevel
    );

    settings.reworkPursuitRacesEnabled = GetPrivateProfileIntA(
                                             "ReworkExtras",
                                             "EnablePursuitRaces",
                                             0,
                                             kReworkExtrasIni
                                         ) != 0;
    settings.abilityKeys = {
        {
            ReadAbilityKey("HelicopterKey", "1"),
            ReadAbilityKey("RoadblockKey", "2"),
            ReadAbilityKey("SpikeStripKey", "3"),
            ReadAbilityKey("AirMunitionsKey", "4"),
        }
    };
    return settings;
}

void SettingsLoader::LoadPoliceCareerBalance()
{
    // Immutable during gameplay: changing rank thresholds requires restart.
    static const bool loaded = []()
    {
        constexpr const char* ranksFile = "SCRIPTS\\CopPlayerAlly\\Config\\PoliceCareer\\Ranks.ini";
        constexpr const char* rewardsFile = "SCRIPTS\\CopPlayerAlly\\Config\\PoliceCareer\\Rewards.ini";
        const auto read = [](const char* file, const char* section, const char* key, std::uint32_t fallback)
        {
            char absoluteFile[MAX_PATH]{};
            const DWORD pathLength = GetFullPathNameA(file, MAX_PATH, absoluteFile, nullptr);
            if (!pathLength || pathLength >= MAX_PATH)
            {
                return fallback;
            }
            char text[64]{};
            const DWORD length = GetPrivateProfileStringA(section, key, "", text, sizeof(text), absoluteFile);
            if (!length)
            {
                return fallback;
            }
            if (length >= sizeof(text) - 1)
            {
                return fallback;
            }
            std::uint64_t value = 0;
            for (const char* p = text; *p; ++p)
            {
                if (*p < '0' || *p > '9')
                {
                    return fallback;
                }
                value = value * 10u + static_cast<unsigned>(*p - '0');
                if (value > std::numeric_limits<std::uint32_t>::max())
                {
                    return fallback;
                }
            }
            return static_cast<std::uint32_t>(value);
        };
        const auto readText = [](
            const char* file,
            const char* section,
            const char* key,
            char* destination,
            DWORD capacity
        )
        {
            char absoluteFile[MAX_PATH]{};
            const DWORD pathLength = GetFullPathNameA(file, MAX_PATH, absoluteFile, nullptr);
            if (!pathLength || pathLength >= MAX_PATH)
            {
                return false;
            }
            char value[512]{};
            const DWORD length = GetPrivateProfileStringA(section, key, "", value, sizeof(value), absoluteFile);
            if (!length)
            {
                return true;
            }
            if (length >= capacity || length >= sizeof(value) - 1)
            {
                return false;
            }
            std::memset(destination, 0, capacity);
            std::memcpy(destination, value, length);
            return true;
        };
        const auto readRussian = [&](
            const char* file,
            const char* section,
            const char* key,
            wchar_t* destination,
            int capacity
        )
        {
            char value[512]{};
            if (!readText(file, section, key, value, sizeof(value)))
            {
                return false;
            }
            if (!value[0])
            {
                return true;
            }
            std::wmemset(destination, 0, capacity);
            return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value, -1, destination, capacity) != 0;
        };
        PoliceCareerBalance balance{};
        balance.rankCount = read(ranksFile, "Ranks", "Count", balance.rankCount);
        bool validRanks = balance.rankCount >= 1 && balance.rankCount <= kPoliceCareerRankCount;
        for (std::size_t i = 0; validRanks && i < balance.rankCount; ++i)
        {
            char section[32]{};
            std::snprintf(section, sizeof(section), "Rank%u", static_cast<unsigned>(i + 1));
            balance.experienceRequired[i] = read(
                ranksFile,
                section,
                "ExperienceRequired",
                balance.experienceRequired[i]
            );
            validRanks = readText(ranksFile, section, "Name", balance.names[i].data(), balance.names[i].size()) &&
                         readRussian(
                             ranksFile,
                             section,
                             "RussianName",
                             balance.russianNames[i].data(),
                             static_cast<int>(balance.russianNames[i].size())
                         );
        }
        balance.arrestExperiencePerHeat = read(rewardsFile, "Arrest", "ExperiencePerHeatLevel", 1000);
        balance.raceExperiencePercent = read(rewardsFile, "RaceVictory", "ExperiencePercentOfCashReward", 100);
        if (!validRanks || !g_pGame->pCareer->pProgression->Configure(balance))
        {
            OutputDebugStringA("[CopPlayerAlly] Invalid Ranks.ini; default ranks retained.\n");
            PoliceCareerBalance defaults{};
            defaults.arrestExperiencePerHeat = balance.arrestExperiencePerHeat;
            defaults.raceExperiencePercent = balance.raceExperiencePercent;
            g_pGame->pCareer->pProgression->Configure(defaults);
        }
        constexpr const char* fleetFile = "SCRIPTS\\CopPlayerAlly\\Config\\PoliceCareer\\Fleet.ini";
        auto defaults = g_pGame->pCareer->pFleet->DefaultConfiguration();
        for (auto& vehicle : defaults.vehicles)
        {
            vehicle.rankIndex = static_cast<std::uint8_t>(std::min<std::size_t>(
                vehicle.rankIndex,
                g_pGame->pCareer->pProgression->Ranks().size() - 1
            ));
        }
        auto fleet = defaults;
        bool validFleet = true;
        for (std::size_t i = 0; i < fleet.vehicles.size(); ++i)
        {
            char section[32]{};
            std::snprintf(section, sizeof(section), "Vehicle%u", static_cast<unsigned>(i + 1));
            auto& vehicle = fleet.vehicles[i];
            validFleet = readText(
                             fleetFile,
                             section,
                             "Model",
                             vehicle.modelName.data(),
                             vehicle.modelName.size()
                         ) && validFleet;
            validFleet = readText(
                             fleetFile,
                             section,
                             "DisplayName",
                             vehicle.displayName.data(),
                             vehicle.displayName.size()
                         ) && validFleet;
            validFleet = readRussian(
                             fleetFile,
                             section,
                             "RussianDisplayName",
                             vehicle.russianDisplayName.data(),
                             vehicle.russianDisplayName.size()
                         ) && validFleet;
            char rank[32]{};
            validFleet = readText(fleetFile, section, "Rank", rank, sizeof(rank)) && validFleet;
            if (rank[0])
            {
                bool found = false;
                for (std::size_t j = 0; j < g_pGame->pCareer->pProgression->Ranks().size(); ++j)
                {
                    char name[32]{};
                    std::snprintf(name, sizeof(name), "Rank%u", static_cast<unsigned>(j + 1));
                    if (!std::strcmp(rank, name))
                    {
                        vehicle.rankIndex = static_cast<std::uint8_t>(j);
                        found = true;
                        break;
                    }
                }
                validFleet = validFleet && found;
            }
        }
        if (!validFleet || !g_pGame->pCareer->pFleet->Configure(fleet))
        {
            OutputDebugStringA("[CopPlayerAlly] Invalid Fleet.ini; default models retained.\n");
            g_pGame->pCareer->pFleet->Configure(defaults);
        }
        constexpr const char* performanceFile = "SCRIPTS\\CopPlayerAlly\\Config\\PoliceCareer\\Performance.ini";
        // Same RankN references as Fleet.ini, resolved after Ranks.ini.
        constexpr const char* performanceSections[] = {
            "Tires",
            "Brakes",
            "Suspension",
            "Transmission",
            "Engine",
            "Induction",
            "Nitrous"
        };
        const auto performanceDefaults = career::CPolicePerformance::DefaultConfiguration();
        auto performance = performanceDefaults;
        bool validPerformance = true;
        for (std::size_t type = 0; type < performance.rankIndices.size(); ++type)
        {
            const int packages = nfs::PerformancePackageCount(static_cast<nfs::PerformancePartType>(type));
            for (int level = 1; level <= packages; ++level)
            {
                char key[32]{};
                std::snprintf(key, sizeof(key), "Stage%d", level);
                char rank[32]{};
                validPerformance = readText(performanceFile, performanceSections[type], key, rank, sizeof(rank)) &&
                                   validPerformance;
                if (!rank[0])
                {
                    continue;
                }
                bool found = false;
                for (std::size_t j = 0; j < PoliceCareerProgression::Ranks().size(); ++j)
                {
                    char name[32]{};
                    std::snprintf(name, sizeof(name), "Rank%u", static_cast<unsigned>(j + 1));
                    if (!std::strcmp(rank, name))
                    {
                        performance.rankIndices[type][level - 1] = static_cast<std::uint8_t>(j);
                        found = true;
                        break;
                    }
                }
                validPerformance = validPerformance && found;
            }
        }
        if (!validPerformance || !g_pGame->pCareer->pPerformance->Configure(performance))
        {
            OutputDebugStringA("[CopPlayerAlly] Invalid Performance.ini; default upgrade ranks retained.\n");
            g_pGame->pCareer->pPerformance->Configure(performanceDefaults);
        }
        return true;
    }();
    (void)loaded;
}

int SettingsLoader::ReadVirtualKey(const char* section, const char* name, const char* fallback)
{
    static constexpr std::size_t kValueCapacity = 64;
    char value[kValueCapacity]{};
    GetPrivateProfileStringA(section, name, fallback, value, sizeof(value), kPluginIni);
    return ParseVirtualKey(value, ParseVirtualKey(fallback, 0));
}

int SettingsLoader::ReadAbilityKey(const char* name, const char* fallback)
{
    return ReadVirtualKey("PoliceAbilities", name, fallback);
}
} // namespace cpa
