#include "core/settings.hpp"

#include <cmath>

namespace cpa {
namespace {

constexpr const char* kPluginIni = "SCRIPTS\\CopPlayerAlly.ini";
constexpr const char* kReworkExtrasIni =
    "SCRIPTS\\ReworkExtrasSettings.ini";
constexpr float kPi = 3.14159265358979323846f;

}  // namespace

int SettingsLoader::ReadAbilityKey(
    const char* name, const char* fallback) {
    return ReadVirtualKey(
        "PoliceAbilities", name, fallback);
}

int SettingsLoader::ReadVirtualKey(
    const char* section,
    const char* name,
    const char* fallback) {
    char value[64]{};
    GetPrivateProfileStringA(
        section, name, fallback, value, sizeof(value),
        kPluginIni);
    return ParseVirtualKey(
        value, ParseVirtualKey(fallback, 0));
}

int SettingsLoader::ParseVirtualKey(
    const char* text, int fallback) {
    if (!text) return fallback;
    while (*text == ' ' || *text == '\t') ++text;

    if (text[0] && !text[1]) {
        char value = text[0];
        if (value >= 'a' && value <= 'z') value -= 32;
        if ((value >= '0' && value <= '9') ||
            (value >= 'A' && value <= 'Z')) {
            return value;
        }
    }

    if ((text[0] == 'F' || text[0] == 'f') &&
        text[1] >= '1' && text[1] <= '9') {
        int number = text[1] - '0';
        if (text[2] >= '0' && text[2] <= '9') {
            number = number * 10 + text[2] - '0';
        }
        if (number >= 1 && number <= 24) {
            return VK_F1 + number - 1;
        }
    }

    constexpr char kNumpadPrefix[] = "NUMPAD";
    bool isNumpad = true;
    for (int index = 0; index < 6; ++index) {
        char value = text[index];
        if (value >= 'a' && value <= 'z') value -= 32;
        if (!value || value != kNumpadPrefix[index]) {
            isNumpad = false;
        }
    }
    if (isNumpad && text[6] >= '0' && text[6] <= '9' && !text[7]) {
        return VK_NUMPAD0 + text[6] - '0';
    }

    if (lstrcmpiA(text, "SPACE") == 0) return VK_SPACE;
    if (lstrcmpiA(text, "SHIFT") == 0) return VK_SHIFT;
    if (lstrcmpiA(text, "CTRL") == 0) return VK_CONTROL;
    if (lstrcmpiA(text, "ALT") == 0) return VK_MENU;
    if (lstrcmpiA(text, "TAB") == 0) return VK_TAB;

    int base = 10;
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        base = 16;
        text += 2;
    }

    int parsedValue = 0;
    bool parsed = false;
    for (; *text; ++text) {
        int digit = -1;
        if (*text >= '0' && *text <= '9') {
            digit = *text - '0';
        } else if (base == 16 && *text >= 'a' && *text <= 'f') {
            digit = *text - 'a' + 10;
        } else if (base == 16 && *text >= 'A' && *text <= 'F') {
            digit = *text - 'A' + 10;
        } else if (*text == ' ' || *text == '\t') {
            break;
        } else {
            return fallback;
        }
        parsedValue = parsedValue * base + digit;
        parsed = true;
    }

    return parsed && parsedValue > 0 && parsedValue <= 255
        ? parsedValue
        : fallback;
}

Settings SettingsLoader::Load() {
    Settings settings{};
    settings.general.enabled = GetPrivateProfileIntA(
        "CopPlayerAlly", "Enabled", 1, kPluginIni) != 0;
    settings.general.requirePursuitRaces = GetPrivateProfileIntA(
        "CopPlayerAlly", "RequirePursuitRaces", 1, kPluginIni) != 0;
    settings.general.debugLog = GetPrivateProfileIntA(
        "CopPlayerAlly", "DebugLog", 0, kPluginIni) != 0;
    settings.general.ignoreTrackBarriers = GetPrivateProfileIntA(
        "CopPlayerAlly", "IgnoreTrackBarriers", 1, kPluginIni) != 0;
    settings.general.showTargetInfo = GetPrivateProfileIntA(
        "CopPlayerAlly", "ShowTargetInfo", 1, kPluginIni) != 0;
    settings.general.debugTargetOverlay = GetPrivateProfileIntA(
        "CopPlayerAlly", "DebugTargetOverlay", 1, kPluginIni) != 0;

    const int retargetInterval = GetPrivateProfileIntA(
        "CopPlayerAlly", "RetargetIntervalMs", 250, kPluginIni);
    settings.general.retargetIntervalMs = static_cast<DWORD>(
        retargetInterval < 50 ? 50 : retargetInterval);

    settings.speedDetection.enabled = GetPrivateProfileIntA(
        "SpeedDetection", "Enabled", 1, kPluginIni) != 0;
    settings.speedDetection.pursuitKey =
        ReadVirtualKey(
            "SpeedDetection", "PursuitKey", "H");
    const int speedLimitKph = GetPrivateProfileIntA(
        "SpeedDetection", "SpeedLimitKph", 80, kPluginIni);
    settings.speedDetection.speedLimitMetersPerSecond =
        (speedLimitKph < 1 ? 1 : speedLimitKph) / 3.6f;

    const int rangeMeters = GetPrivateProfileIntA(
        "SpeedDetection", "RangeMeters", 140, kPluginIni);
    settings.speedDetection.rangeMeters =
        static_cast<float>(rangeMeters < 10 ? 10 : rangeMeters);

    int fieldOfViewDegrees = GetPrivateProfileIntA(
        "SpeedDetection", "FieldOfViewDegrees", 120, kPluginIni);
    if (fieldOfViewDegrees < 10) fieldOfViewDegrees = 10;
    if (fieldOfViewDegrees > 360) fieldOfViewDegrees = 360;
    settings.speedDetection.fieldOfViewCosine = std::cos(
        fieldOfViewDegrees * 0.5f * kPi / 180.0f);

    const int confirmationMs = GetPrivateProfileIntA(
        "SpeedDetection", "ConfirmationMs", 500, kPluginIni);
    settings.speedDetection.confirmationMs = static_cast<DWORD>(
        confirmationMs < 0 ? 0 : confirmationMs);

    const int cooldownMs = GetPrivateProfileIntA(
        "SpeedDetection", "RequestCooldownMs", 2000, kPluginIni);
    settings.speedDetection.requestCooldownMs = static_cast<DWORD>(
        cooldownMs < 250 ? 250 : cooldownMs);

    settings.siren.enabled = GetPrivateProfileIntA(
        "PoliceSiren", "Enabled", 1, kPluginIni) != 0;
    const int sirenState = GetPrivateProfileIntA(
        "PoliceSiren", "ActiveState", 1, kPluginIni);
    settings.siren.activeState =
        sirenState < 0 || sirenState > 3 ? 1 : sirenState;
    settings.siren.followGameCarVolume = GetPrivateProfileIntA(
        "PoliceSiren", "FollowGameCarVolume", 1, kPluginIni) != 0;
    const int sirenVolume = GetPrivateProfileIntA(
        "PoliceSiren", "Volume", 100, kPluginIni);
    settings.siren.volumePercent =
        sirenVolume < 0 ? 0 : (sirenVolume > 100 ? 100 : sirenVolume);

    settings.bullhorn.enabled = GetPrivateProfileIntA(
        "PoliceBullhorn", "Enabled", 1, kPluginIni) != 0;
    const int bullhornRange = GetPrivateProfileIntA(
        "PoliceBullhorn", "RangeMeters", 45, kPluginIni);
    settings.bullhorn.rangeMeters = static_cast<float>(
        bullhornRange < 10 ? 10 : bullhornRange);
    const int bullhornInitialDelay = GetPrivateProfileIntA(
        "PoliceBullhorn", "InitialDelayMs", 6000, kPluginIni);
    settings.bullhorn.initialDelayMs = static_cast<DWORD>(
        bullhornInitialDelay < 0 ? 0 : bullhornInitialDelay);
    const int bullhornRepeatInterval = GetPrivateProfileIntA(
        "PoliceBullhorn", "RepeatIntervalMs", 15000, kPluginIni);
    settings.bullhorn.repeatIntervalMs = static_cast<DWORD>(
        bullhornRepeatInterval < 3000
            ? 3000
            : bullhornRepeatInterval);

    settings.targetSelection.nextTargetKey =
        ReadVirtualKey(
            "TargetSelection",
            "NextTargetKey",
            "TAB");

    settings.racerHeat.enabled = GetPrivateProfileIntA(
        "RacerHeat", "Enabled", 1, kPluginIni) != 0;
    const auto clampHeatLevel =
        [](int value, int fallback) {
            if (value < 1) return fallback;
            return value > 10 ? 10 : value;
        };
    settings.racerHeat.freeroamMinimumLevel =
        clampHeatLevel(
            GetPrivateProfileIntA(
                "RacerHeat",
                "FreeroamMinimumLevel",
                3, kPluginIni),
            3);
    settings.racerHeat.raceMinimumLevel =
        clampHeatLevel(
            GetPrivateProfileIntA(
                "RacerHeat",
                "RaceMinimumLevel",
                3, kPluginIni),
            3);
    settings.racerHeat.fallbackMaximumLevel =
        clampHeatLevel(
            GetPrivateProfileIntA(
                "RacerHeat",
                "FallbackMaximumLevel",
                5, kPluginIni),
            5);

    int backupArrivalSeconds = GetPrivateProfileIntA(
        "PoliceBackup", "ArrivalSeconds", 8, kPluginIni);
    if (backupArrivalSeconds < 3) backupArrivalSeconds = 3;
    if (backupArrivalSeconds > 60) backupArrivalSeconds = 60;
    settings.policeBackup.arrivalMs =
        static_cast<DWORD>(backupArrivalSeconds * 1000);
    GetPrivateProfileStringA(
        "PoliceBackup", "FallbackVehicle", "copmidsize",
        settings.policeBackup.fallbackVehicle,
        static_cast<DWORD>(
            sizeof(settings.policeBackup.fallbackVehicle)),
        kPluginIni);
    if (!settings.policeBackup.fallbackVehicle[0]) {
        lstrcpynA(
            settings.policeBackup.fallbackVehicle,
            "copmidsize",
            static_cast<int>(
                sizeof(settings.policeBackup.fallbackVehicle)));
    }

    settings.policeFleet.enabled = GetPrivateProfileIntA(
        "PoliceFleet", "Enabled", 0, kPluginIni) != 0;

    settings.policeCareer.menuEnabled = GetPrivateProfileIntA(
        "PoliceCareer", "MenuEnabled", 1, kPluginIni) != 0;

    settings.reworkPursuitRacesEnabled = GetPrivateProfileIntA(
        "ReworkExtras", "EnablePursuitRaces", 0, kReworkExtrasIni) != 0;
    settings.abilityKeys = {{
        ReadAbilityKey("HelicopterKey", "1"),
        ReadAbilityKey("RoadblockKey", "2"),
        ReadAbilityKey("SpikeStripKey", "3"),
        ReadAbilityKey("AirMunitionsKey", "4"),
    }};
    return settings;
}

}  // namespace cpa
