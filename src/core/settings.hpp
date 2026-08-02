#pragma once

#include <windows.h>

#include <array>

namespace cpa {

struct GeneralSettings {
    bool enabled = true;
    bool requirePursuitRaces = true;
    bool debugLog = false;
    bool ignoreTrackBarriers = true;
    bool showTargetInfo = true;
    bool debugTargetOverlay = true;
    DWORD retargetIntervalMs = 250;
};

struct SpeedDetectionSettings {
    bool enabled = true;
    int pursuitKey = 'H';
    float speedLimitMetersPerSecond = 80.0f / 3.6f;
    float rangeMeters = 140.0f;
    float fieldOfViewCosine = 0.5f;
    DWORD confirmationMs = 500;
    DWORD requestCooldownMs = 2000;
};

struct SirenSettings {
    bool enabled = true;
    int activeState = 1;
    bool followGameCarVolume = true;
    int volumePercent = 100;
};

struct BullhornSettings {
    bool enabled = true;
    float rangeMeters = 45.0f;
    DWORD initialDelayMs = 6000;
    DWORD repeatIntervalMs = 15000;
};

struct TargetSelectionSettings {
    int nextTargetKey = VK_TAB;
};

struct RacerHeatSettings {
    bool enabled = true;
    int freeroamMinimumLevel = 3;
    int raceMinimumLevel = 3;
    int fallbackMaximumLevel = 5;
};

struct PoliceBackupSettings {
    DWORD arrivalMs = 8000;
    char fallbackVehicle[32] = "copmidsize";
};

struct PoliceFleetSettings {
    // Temporary developer gate. The final mode enables assignment only after
    // the active profile has been positively identified as Police Career.
    bool enabled = false;
};

struct PoliceCareerSettings {
    bool menuEnabled = true;
};

struct Settings {
    GeneralSettings general;
    SpeedDetectionSettings speedDetection;
    SirenSettings siren;
    BullhornSettings bullhorn;
    TargetSelectionSettings targetSelection;
    RacerHeatSettings racerHeat;
    PoliceBackupSettings policeBackup;
    PoliceFleetSettings policeFleet;
    PoliceCareerSettings policeCareer;
    std::array<int, 4> abilityKeys{{'1', '2', '3', '4'}};
    bool reworkPursuitRacesEnabled = false;
};

class SettingsLoader final {
public:
    static int ParseVirtualKey(const char* text, int fallback);
    static Settings Load();

private:
    static int ReadVirtualKey(
        const char* section,
        const char* name,
        const char* fallback);
    static int ReadAbilityKey(
        const char* name, const char* fallback);
};

}  // namespace cpa
