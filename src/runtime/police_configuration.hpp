#pragma once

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

    DWORD m_dwRetargetInterval = 250;
    int m_nPursuitKey = 'H';
    float m_fSpeedLimit = 80.0f / 3.6f;
    float m_fDetectionRange = 140.0f;
    float m_fDetectionFOVCosine = 0.5f;
    DWORD m_dwDetectionConfirmation = 500;
    DWORD m_dwPursuitRequestCooldown = 2000;

    int m_nSirenOnState = 1;
    int m_nSirenVolumePercent = 100;
    float m_fBullhornRange = 45.0f;
    DWORD m_dwBullhornInitialDelay = 6000;
    DWORD m_dwBullhornRepeatInterval = 15000;
    int m_nNextTargetKey = VK_TAB;
    int m_nFreeroamMinimumHeat = 3;
    int m_nRaceMinimumHeat = 3;
    int m_nFallbackMaximumHeat = 5;
    DWORD m_dwBackupArrivalMs = 8000;
    char m_szBackupFallbackVehicle[32] = "copmidsize";

    AbilityKeyBinding m_abilityKeys[4] = {
        {'1', VK_NUMPAD8, nullptr},
        {'2', VK_NUMPAD6, nullptr},
        {'3', VK_NUMPAD2, nullptr},
        {'4', VK_NUMPAD4, nullptr},
    };
};

} // namespace cpa
