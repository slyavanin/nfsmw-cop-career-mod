#include "core/settings.hpp"

#include <cstddef>
#include "core/constants/settings_constants.hpp"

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
    settings.general.enabled = GetPrivateProfileIntA("CopPlayerAlly", "Enabled", 1, kPluginIni) != 0;
    settings.general.requirePursuitRaces = GetPrivateProfileIntA(
                                               "CopPlayerAlly",
                                               "RequirePursuitRaces",
                                               1,
                                               kPluginIni
                                           ) != 0;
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

    settings.speedDetection.enabled = GetPrivateProfileIntA("SpeedDetection", "Enabled", 1, kPluginIni) != 0;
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

    settings.racerHeat.enabled = GetPrivateProfileIntA("RacerHeat", "Enabled", 1, kPluginIni) != 0;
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

    int backupArrivalSeconds = GetPrivateProfileIntA(
        "PoliceBackup",
        "ArrivalSeconds",
        settings_constant::DefaultBackupArrivalSeconds,
        kPluginIni
    );
    if (backupArrivalSeconds < settings_constant::MinimumBackupArrivalSeconds)
    {
        backupArrivalSeconds = settings_constant::MinimumBackupArrivalSeconds;
    }
    if (backupArrivalSeconds > settings_constant::MaximumBackupArrivalSeconds)
    {
        backupArrivalSeconds = settings_constant::MaximumBackupArrivalSeconds;
    }
    settings.policeBackup.arrivalMs = static_cast<DWORD>(
        backupArrivalSeconds * settings_constant::MillisecondsPerSecond);
    GetPrivateProfileStringA(
        "PoliceBackup",
        "FallbackVehicle",
        "copmidsize",
        settings.policeBackup.fallbackVehicle,
        sizeof(settings.policeBackup.fallbackVehicle),
        kPluginIni
    );
    if (!settings.policeBackup.fallbackVehicle[0])
    {
        lstrcpynA(settings.policeBackup.fallbackVehicle, "copmidsize", sizeof(settings.policeBackup.fallbackVehicle));
    }

    settings.policeFleet.enabled = GetPrivateProfileIntA("PoliceFleet", "Enabled", 0, kPluginIni) != 0;

    settings.policeCareer.menuEnabled = GetPrivateProfileIntA("PoliceCareer", "MenuEnabled", 1, kPluginIni) != 0;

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
