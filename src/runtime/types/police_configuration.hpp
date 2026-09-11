#pragma once

#include <cstddef>

#include "core/constants/settings_constants.hpp"

#include <windows.h>

#include "contracts/ability_key_binding.hpp"

namespace cpa
{
struct SPoliceConfiguration
{
    bool m_bEnabled = true;
    bool m_bRequirePursuitRaces = true;
    bool m_bReworkPursuitRacesEnabled = true;
    bool m_bDebugLog = false;
    bool m_bIgnoreTrackBarriers = true;
    bool m_bSirenEnabled = true;
    bool m_bSirenFollowsGameCarVolume = true;
    bool m_bShowTargetInfo = false;
    bool m_bDebugTargetOverlay = true;
    bool m_bSpeedDetectionEnabled = true;
    bool m_bBullhornEnabled = true;
    bool m_bRacerHeatEnabled = true;
    bool m_bPoliceFleetEnabled = false;
    bool m_bPoliceCareerMenuEnabled = true;

    DWORD m_dwRetargetInterval = settings_constant::DefaultRetargetIntervalMs;
    int m_nPursuitKey = 'H';
    float m_fSpeedLimit = settings_constant::DefaultSpeedLimitKph /
                          settings_constant::KilometersPerHourPerMeterPerSecond;
    float m_fDetectionRange = settings_constant::DefaultDetectionRangeMeters;
    float m_fDetectionFOVCosine = settings_constant::DefaultFieldOfViewCosine;
    DWORD m_dwDetectionConfirmation = settings_constant::DefaultConfirmationMs;
    DWORD m_dwPursuitRequestCooldown = settings_constant::DefaultRequestCooldownMs;

    int m_nSirenOnState = 1;
    int m_nSirenVolumePercent = settings_constant::DefaultSirenVolumePercent;
    float m_fBullhornRange = settings_constant::DefaultBullhornRangeMeters;
    DWORD m_dwBullhornInitialDelay = settings_constant::DefaultBullhornInitialDelayMs;
    DWORD m_dwBullhornRepeatInterval = settings_constant::DefaultBullhornRepeatIntervalMs;
    int m_nNextTargetKey = VK_TAB;
    int m_nFreeroamMinimumHeat = settings_constant::DefaultMinimumHeatLevel;
    int m_nRaceMinimumHeat = settings_constant::DefaultMinimumHeatLevel;
    int m_nFallbackMaximumHeat = settings_constant::DefaultMaximumHeatLevel;
    DWORD m_dwBackupArrivalMs = settings_constant::DefaultBackupArrivalSeconds *
                                settings_constant::MillisecondsPerSecond;
    static constexpr std::size_t kBackupFallbackVehicleCapacity = 32;
    char m_szBackupFallbackVehicle[kBackupFallbackVehicleCapacity] = "copmidsize";

    AbilityKeyBinding m_abilityKeys[AbilityKeyCount] = {
        {'1', VK_NUMPAD8, nullptr},
        {'2', VK_NUMPAD6, nullptr},
        {'3', VK_NUMPAD2, nullptr},
        {'4', VK_NUMPAD4, nullptr},
    };
};
} // namespace cpa
