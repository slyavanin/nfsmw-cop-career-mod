#pragma once

#include "contracts/ability_key_binding.hpp"

#include <cstddef>

#include "core/constants/settings_constants.hpp"

#include <windows.h>

#include <array>

namespace cpa
{
struct GeneralSettings
{
    bool enabled = true;
    bool requirePursuitRaces = true;
    bool debugLog = false;
    bool ignoreTrackBarriers = true;
    bool showTargetInfo = true;
    bool debugTargetOverlay = true;
    DWORD retargetIntervalMs = settings_constant::DefaultRetargetIntervalMs;
};

struct SpeedDetectionSettings
{
    bool enabled = true;
    int pursuitKey = 'H';
    float speedLimitMetersPerSecond = settings_constant::DefaultSpeedLimitKph /
                                      settings_constant::KilometersPerHourPerMeterPerSecond;
    float rangeMeters = settings_constant::DefaultDetectionRangeMeters;
    float fieldOfViewCosine = settings_constant::DefaultFieldOfViewCosine;
    DWORD confirmationMs = settings_constant::DefaultConfirmationMs;
    DWORD requestCooldownMs = settings_constant::DefaultRequestCooldownMs;
};

struct SirenSettings
{
    bool enabled = true;
    int activeState = 1;
    bool followGameCarVolume = true;
    int volumePercent = settings_constant::InitialSirenVolumePercent;
};

struct BullhornSettings
{
    bool enabled = true;
    float rangeMeters = settings_constant::DefaultBullhornRangeMeters;
    DWORD initialDelayMs = settings_constant::DefaultBullhornInitialDelayMs;
    DWORD repeatIntervalMs = settings_constant::DefaultBullhornRepeatIntervalMs;
};

struct TargetSelectionSettings
{
    int nextTargetKey = VK_TAB;
};

struct RacerHeatSettings
{
    bool enabled = true;
    int freeroamMinimumLevel = 1;
    int raceMinimumLevel = 1;
    int fallbackMaximumLevel = settings_constant::DefaultMaximumHeatLevel;
};

struct PoliceBackupSettings
{
    DWORD arrivalMs = settings_constant::DefaultBackupArrivalSeconds * settings_constant::MillisecondsPerSecond;
    static constexpr std::size_t kFallbackVehicleCapacity = 32;
    char fallbackVehicle[kFallbackVehicleCapacity] = "copmidsize";
};

struct PoliceFleetSettings
{
    // Temporary developer gate. The final mode enables assignment only after
    // the active profile has been positively identified as Police Career.
    bool enabled = false;
};

struct PoliceCareerSettings
{
    bool menuEnabled = true;
};

struct Settings
{
    GeneralSettings general;
    SpeedDetectionSettings speedDetection;
    SirenSettings siren;
    BullhornSettings bullhorn;
    TargetSelectionSettings targetSelection;
    RacerHeatSettings racerHeat;
    PoliceBackupSettings policeBackup;
    PoliceFleetSettings policeFleet;
    PoliceCareerSettings policeCareer;
    std::array<int, AbilityKeyCount> abilityKeys{{'1', '2', '3', '4'}};
    bool reworkPursuitRacesEnabled = false;
};

class SettingsLoader final
{
public:
    static int ParseVirtualKey(const char* text, int fallback);
    static Settings Load();

private:
    static int ReadVirtualKey(const char* section, const char* name, const char* fallback);
    static int ReadAbilityKey(const char* name, const char* fallback);
};
} // namespace cpa
