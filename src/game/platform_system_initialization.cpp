#include "game/platform_system.hpp"
#include "game/game.hpp"

#include "audio/audio_constants.hpp"
#include "career/frontend/police_garage.hpp"
#include "platform/game_memory.hpp"
#include "platform/logger.hpp"
#include "game/settings.hpp"
#include "physics/collision_filters.hpp"
#include "platform/mw05/executable_profile.hpp"
#include "platform/mw05/native.hpp"
#include "platform/runtime_constants.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace cpa::runtime
{
using namespace cpa::hooks;
using namespace cpa::profile;

void CPlatformSystem::DebugWrite(const char* message)
{
    g_pGame->pPlatform->pLogger->Write(message, m_config.m_bDebugLog);
}

bool CPlatformSystem::InstallFinalAudioSnapshotHook()
{
    if (!m_config.m_bSirenEnabled)
    {
        DebugWrite("player police siren disabled in INI");
        return true;
    }
    return m_hookInstaller.InstallFinalAudioSnapshotHook();
}

bool CPlatformSystem::InstallCarSfxSirenBindHook()
{
    if (!m_config.m_bSirenEnabled)
    {
        return true;
    }
    return m_hookInstaller.InstallCarSfxSirenBindHook();
}

bool CPlatformSystem::InstallCarSfxContainerRecorderHook()
{
    if (!m_config.m_bSirenEnabled)
    {
        return true;
    }
    return m_hookInstaller.InstallCarSfxContainerRecorderHook();
}

void CPlatformSystem::LoadConfiguration()
{
    pSettings->InitializePoliceCareerBalanceOnce();
    ApplyConfiguration(pSettings->Read());
}

void CPlatformSystem::ApplyConfiguration(
    const Settings& settings)
{
    for (std::size_t index = 0; index < settings.cases.size(); ++index)
    {
        PoliceCampaignDirector::ConfigureCase(PoliceCampaignDirector::Cases()[index].nActiveBin, settings.cases[index]);
    }
    m_config.m_objectives = settings.objectives;
    m_config.m_bEnabled = settings.general.enabled;
    m_config.m_bDebugLog = settings.general.debugLog;
    m_config.m_bIgnoreTrackBarriers = settings.general.ignoreTrackBarriers;
    m_config.m_bShowTargetInfo = settings.general.showTargetInfo;
    m_config.m_bDebugTargetOverlay = settings.general.debugTargetOverlay;
    m_config.m_dwRetargetInterval = settings.general.retargetIntervalMs;

    m_config.m_nPursuitKey = settings.speedDetection.pursuitKey;
    m_config.m_fSpeedLimit = settings.speedDetection.speedLimitMetersPerSecond;
    m_config.m_fDetectionRange = settings.speedDetection.rangeMeters;
    m_config.m_fDetectionFOVCosine = settings.speedDetection.fieldOfViewCosine;
    m_config.m_dwDetectionConfirmation = settings.speedDetection.confirmationMs;
    m_config.m_dwPursuitRequestCooldown = settings.speedDetection.requestCooldownMs;
    m_config.m_nNextTargetKey = settings.targetSelection.nextTargetKey;
    m_config.m_nFreeroamMinimumHeat = settings.racerHeat.freeroamMinimumLevel;
    m_config.m_nRaceMinimumHeat = settings.racerHeat.raceMinimumLevel;
    m_config.m_nFallbackMaximumHeat = settings.racerHeat.fallbackMaximumLevel;
    SRacerHeatConfiguration heatConfiguration{};
    heatConfiguration.m_fFreeroamMinimum = static_cast<float>(m_config.m_nFreeroamMinimumHeat);
    heatConfiguration.m_fRaceMinimum = static_cast<float>(m_config.m_nRaceMinimumHeat);
    heatConfiguration.m_fFallbackMaximum = static_cast<float>(m_config.m_nFallbackMaximumHeat);
    g_pGame->pPursuit->pTargeting->RacerHeat().Configure(heatConfiguration);

    m_config.m_bSirenEnabled = settings.siren.enabled;
    m_config.m_nSirenOnState = settings.siren.activeState;
    m_config.m_bSirenFollowsGameCarVolume = settings.siren.followGameCarVolume;
    // CARSFX_Siren uses -1 as its only inactive mode. Starting at the
    // configured on-state creates a hidden voice before the first pursuit
    // and lets its layered event survive across later activations.
    g_pGame->pSound->Siren().GetState().m_nLiveState = kNativeSirenOff;
    m_config.m_nSirenVolumePercent = settings.siren.volumePercent;
    m_config.m_bBullhornEnabled = settings.bullhorn.enabled;
    m_config.m_fBullhornRange = settings.bullhorn.rangeMeters;
    m_config.m_dwBullhornInitialDelay = settings.bullhorn.initialDelayMs;
    m_config.m_dwBullhornRepeatInterval = settings.bullhorn.repeatIntervalMs;
    g_pGame->pSound->Bullhorn().Configure(m_config.m_dwBullhornInitialDelay, m_config.m_dwBullhornRepeatInterval);
    m_config.m_bReworkPursuitRacesEnabled = settings.reworkPursuitRacesEnabled;
    for (std::size_t index = 0; index < settings.abilityKeys.size(); ++index)
    {
        m_config.m_abilityKeys[index].configuredKey = settings.abilityKeys[index];
    }
}

bool CPlatformSystem::ValidateRacerHeatCapability()
{
    const auto* setter = reinterpret_cast<const std::uint8_t*>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::SetPerpetratorHeat
    ));
    if (!g_pGame->pPlatform->pMemory->IsReadable(setter, sizeof(kExpectedSetPerpetratorHeatPrologue)) || std::memcmp(
            setter,
            kExpectedSetPerpetratorHeatPrologue,
            sizeof(kExpectedSetPerpetratorHeatPrologue)
        ) != 0)
    {
        SRacerHeatConfiguration configuration{};
        configuration.m_bEnabled = false;
        g_pGame->pPursuit->pTargeting->RacerHeat().Configure(configuration);
        DebugWrite("unsupported speed.exe: IPerpetrator::SetHeat " "signature mismatch; AI racer Heat disabled");
        return false;
    }
    return true;
}
} // namespace cpa::runtime
