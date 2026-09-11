#include "runtime/police_runtime.hpp"

#include "audio/constants/audio_constants.hpp"
#include "career/police_garage.hpp"
#include "core/game_memory.hpp"
#include "core/logger.hpp"
#include "core/settings.hpp"
#include "nfs/collision_filters.hpp"
#include "nfs/mw05/executable_profile.hpp"
#include "nfs/mw05/native.hpp"
#include "runtime/constants/runtime_constants.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace cpa::runtime {

using namespace cpa::hooks;
using namespace cpa::profile;

// Constructors only retain sibling references. Native callbacks are installed
// by Initialize after every component and its owned state have been constructed.
PoliceRuntime::PoliceRuntime()
    : m_pursuitComponent(
          &LogMessage, m_config, m_hooks,
          m_audioComponent, m_backupComponent, m_careerComponent,
          m_hudComponent, m_raceComponent, m_targetingComponent),
      m_targetingComponent(
          &LogMessage, m_config, m_hooks,
          m_audioComponent, m_hudComponent, m_pursuitComponent, m_raceComponent),
      m_raceComponent(
          &LogMessage, m_config, m_hooks,
          m_audioComponent, m_careerComponent, m_pursuitComponent,
          m_targetingComponent),
      m_audioComponent(
          &LogMessage, m_config, m_hooks,
          m_hudComponent, m_pursuitComponent, m_raceComponent,
          m_targetingComponent),
      m_hudComponent(
          &LogMessage, m_config, m_hooks,
          m_audioComponent, m_backupComponent, m_careerComponent,
          m_pursuitComponent, m_raceComponent, m_targetingComponent),
      m_backupComponent(
          &LogMessage, m_config, m_hooks, m_pursuitComponent, m_raceComponent),
      m_careerComponent(&LogMessage, m_config, m_hooks) {}

void PoliceRuntime::DebugWrite(const char* message) {
    cpa::Logger::Write(message, m_config.m_bDebugLog);
}

PoliceRuntime& PoliceRuntime::Instance() {
    static PoliceRuntime instance;
    return instance;
}

DWORD PoliceRuntime::Initialize() {
    return InitializeRuntime();
}

bool PoliceRuntime::InstallOffRoadPerpetratorGuard() {
    return m_hookInstaller.InstallOffRoadPerpetratorGuard();
}

bool PoliceRuntime::InstallRacerDriveTaskArrestHook() {
    return m_hookInstaller.InstallRacerDriveTaskArrestHook();
}

bool PoliceRuntime::InstallVehicleForceStopOffHook() {
    return m_hookInstaller.InstallVehicleForceStopOffHook();
}

bool PoliceRuntime::InstallArrestedRacerMinimapHook() {
    return m_hookInstaller.InstallArrestedRacerMinimapHook();
}

bool PoliceRuntime::InstallPoliceMinimapVisibilityHook() {
    return m_hookInstaller.InstallPoliceMinimapVisibilityHook();
}

bool PoliceRuntime::InstallKnockoutRacerDetour() {
    return m_hookInstaller.InstallKnockoutRacerDetour();
}

bool PoliceRuntime::InstallNotifyRaceFinishedDetour() {
    return m_hookInstaller.InstallNotifyRaceFinishedDetour();
}

bool PoliceRuntime::InstallScriptSpawnCopDetour() {
    return m_hookInstaller.InstallScriptSpawnCopDetour();
}

bool PoliceRuntime::InstallMusicFlowSetControlDetour() {
    return m_hookInstaller.InstallMusicFlowSetControlDetour();
}

bool PoliceRuntime::InstallMusicFlowStopInteractiveDetour() {
    return m_hookInstaller.InstallMusicFlowStopInteractiveDetour();
}

bool PoliceRuntime::InstallMusicFlowStartLicensedDetour() {
    return m_hookInstaller.InstallMusicFlowStartLicensedDetour();
}

bool PoliceRuntime::InstallEaxCopLostVisualHook() {
    return m_hookInstaller.InstallEaxCopLostVisualHook();
}

bool PoliceRuntime::InstallSetCopGoalDetour() {
    return m_hookInstaller.InstallSetCopGoalDetour();
}

bool PoliceRuntime::InstallHudTickHook() {
    return m_hookInstaller.InstallHudTickHook();
}

bool PoliceRuntime::InstallFEPackageStartupHook() {
    if (!m_config.m_bPoliceFleetEnabled && !m_config.m_bPoliceCareerMenuEnabled) return true;
    return m_hookInstaller.InstallFEPackageStartupHook();
}

bool PoliceRuntime::InstallCarSelectRefreshHook() {
    if (!m_config.m_bPoliceCareerMenuEnabled) return true;
    return m_hookInstaller.InstallCarSelectRefreshHook();
}

bool PoliceRuntime::InstallCarSelectNotifyHook() {
    if (!m_config.m_bPoliceCareerMenuEnabled) return true;
    return m_hookInstaller.InstallCarSelectNotifyHook();
}

bool PoliceRuntime::InstallHudPackageLoadHook() {
    return m_hookInstaller.InstallHudPackageLoadHook();
}

bool PoliceRuntime::InstallMinimapTickHook() {
    return m_hookInstaller.InstallMinimapTickHook();
}

bool PoliceRuntime::InstallFindInterfaceHook() {
    return m_hookInstaller.InstallFindInterfaceHook();
}

bool PoliceRuntime::InstallCopManagerAddVehicleHook() {
    return m_hookInstaller.InstallCopManagerAddVehicleHook();
}

bool PoliceRuntime::InstallCopManagerUpdateHook() {
    return m_hookInstaller.InstallCopManagerUpdateHook();
}

bool PoliceRuntime::InstallPursuitSupportRequestHook() {
    return m_hookInstaller.InstallPursuitSupportRequestHook();
}

bool PoliceRuntime::InstallSoundAiSyncPursuitHook() {
    return m_hookInstaller.InstallSoundAiSyncPursuitHook();
}

bool PoliceRuntime::InstallSoundAiUpdateVoiceActorsHook() {
    return m_hookInstaller.InstallSoundAiUpdateVoiceActorsHook();
}

bool PoliceRuntime::InstallSoundAiUpdatePoliceVehiclesHook() {
    return m_hookInstaller.InstallSoundAiUpdatePoliceVehiclesHook();
}

bool PoliceRuntime::InstallRacerBustedUpdateRanksHook() {
    return m_hookInstaller.InstallRacerBustedUpdateRanksHook();
}

bool PoliceRuntime::InstallFinalAudioSnapshotHook() {
    if (!m_config.m_bSirenEnabled) {
        DebugWrite("player police siren disabled in INI");
        return true;
    }
    return m_hookInstaller.InstallFinalAudioSnapshotHook();
}

bool PoliceRuntime::InstallSoundControlFlagHook() {
    return m_hookInstaller.InstallSoundControlFlagHook();
}

bool PoliceRuntime::InstallCarSfxSirenBindHook() {
    if (!m_config.m_bSirenEnabled) return true;
    return m_hookInstaller.InstallCarSfxSirenBindHook();
}

bool PoliceRuntime::InstallCarSfxContainerRecorderHook() {
    if (!m_config.m_bSirenEnabled) return true;
    return m_hookInstaller.InstallCarSfxContainerRecorderHook();
}

void PoliceRuntime::LoadConfiguration() {
    const cpa::Settings settings = cpa::SettingsLoader::Load();
    m_config.m_bEnabled = settings.general.enabled;
    m_config.m_bRequirePursuitRaces = settings.general.requirePursuitRaces;
    m_config.m_bDebugLog = settings.general.debugLog;
    m_config.m_bIgnoreTrackBarriers = settings.general.ignoreTrackBarriers;
    m_config.m_bShowTargetInfo = settings.general.showTargetInfo;
    m_config.m_bDebugTargetOverlay = settings.general.debugTargetOverlay;
    m_config.m_dwRetargetInterval = settings.general.retargetIntervalMs;

    m_config.m_bSpeedDetectionEnabled = settings.speedDetection.enabled;
    m_config.m_nPursuitKey =
        settings.speedDetection.pursuitKey;
    m_config.m_fSpeedLimit =
        settings.speedDetection.speedLimitMetersPerSecond;
    m_config.m_fDetectionRange = settings.speedDetection.rangeMeters;
    m_config.m_fDetectionFOVCosine = settings.speedDetection.fieldOfViewCosine;
    m_config.m_dwDetectionConfirmation = settings.speedDetection.confirmationMs;
    m_config.m_dwPursuitRequestCooldown =
        settings.speedDetection.requestCooldownMs;
    m_config.m_nNextTargetKey =
        settings.targetSelection.nextTargetKey;
    m_config.m_bRacerHeatEnabled =
        settings.racerHeat.enabled;
    m_config.m_bPoliceFleetEnabled =
        settings.policeFleet.enabled;
    m_config.m_bPoliceCareerMenuEnabled =
        settings.policeCareer.menuEnabled;
    m_config.m_nFreeroamMinimumHeat =
        settings.racerHeat.freeroamMinimumLevel;
    m_config.m_nRaceMinimumHeat =
        settings.racerHeat.raceMinimumLevel;
    m_config.m_nFallbackMaximumHeat =
        settings.racerHeat.fallbackMaximumLevel;
    m_config.m_dwBackupArrivalMs =
        settings.policeBackup.arrivalMs;
    lstrcpynA(
        m_config.m_szBackupFallbackVehicle,
        settings.policeBackup.fallbackVehicle,
        static_cast<int>(
            sizeof(m_config.m_szBackupFallbackVehicle)));
    cpa::SRacerHeatConfiguration heatConfiguration{};
    heatConfiguration.m_bEnabled =
        m_config.m_bRacerHeatEnabled;
    heatConfiguration.m_fFreeroamMinimum =
        static_cast<float>(
            m_config.m_nFreeroamMinimumHeat);
    heatConfiguration.m_fRaceMinimum =
        static_cast<float>(
            m_config.m_nRaceMinimumHeat);
    heatConfiguration.m_fFallbackMaximum =
        static_cast<float>(
            m_config.m_nFallbackMaximumHeat);
    m_targetingComponent.RacerHeat().Configure(heatConfiguration);

    m_config.m_bSirenEnabled = settings.siren.enabled;
    m_config.m_nSirenOnState = settings.siren.activeState;
    m_config.m_bSirenFollowsGameCarVolume =
        settings.siren.followGameCarVolume;
    // CARSFX_Siren uses -1 as its only inactive mode. Starting at the
    // configured on-state creates a hidden voice before the first pursuit
    // and lets its layered event survive across later activations.
    m_audioComponent.Siren().GetState().m_nLiveState = kNativeSirenOff;
    m_config.m_nSirenVolumePercent = settings.siren.volumePercent;
    m_config.m_bBullhornEnabled = settings.bullhorn.enabled;
    m_config.m_fBullhornRange = settings.bullhorn.rangeMeters;
    m_config.m_dwBullhornInitialDelay =
        settings.bullhorn.initialDelayMs;
    m_config.m_dwBullhornRepeatInterval =
        settings.bullhorn.repeatIntervalMs;
    m_pursuitComponent.Pursuit().GetBullhorn().Configure(
        m_config.m_dwBullhornInitialDelay,
        m_config.m_dwBullhornRepeatInterval);
    m_config.m_bReworkPursuitRacesEnabled = settings.reworkPursuitRacesEnabled;
    for (std::size_t index = 0;
         index < settings.abilityKeys.size();
         ++index) {
        m_config.m_abilityKeys[index].configuredKey =
            settings.abilityKeys[index];
    }
}

bool PoliceRuntime::ValidateRacerHeatCapability() {
    if (!m_config.m_bRacerHeatEnabled)
    {
        return true;
    }
    const auto* setter =
        reinterpret_cast<const std::uint8_t*>(
            cpa::GameMemory::Rebase(
                game::address::function::
                    SetPerpetratorHeat));
    if (!cpa::GameMemory::IsReadable(
            setter,
            sizeof(
                kExpectedSetPerpetratorHeatPrologue)) ||
        std::memcmp(
            setter,
            kExpectedSetPerpetratorHeatPrologue,
            sizeof(
                kExpectedSetPerpetratorHeatPrologue)) != 0)
    {
        m_config.m_bRacerHeatEnabled = false;
        cpa::SRacerHeatConfiguration configuration{};
        configuration.m_bEnabled = false;
        m_targetingComponent.RacerHeat().Configure(configuration);
        DebugWrite(
            "unsupported speed.exe: IPerpetrator::SetHeat "
            "signature mismatch; AI racer Heat disabled");
        return false;
    }
    return true;
}

DWORD PoliceRuntime::InitializeRuntime() {
    cpa::GameMemory::Initialize(GetModuleHandleA(nullptr));
    LoadConfiguration();
    ValidateRacerHeatCapability();
    DebugWrite(kBuildId);
    if (!m_config.m_bEnabled) {
        DebugWrite("disabled in CopPlayerAlly.ini");
        return 0;
    }
    if (m_config.m_bPoliceCareerMenuEnabled &&
        !m_careerComponent.PoliceCareerProfile().Install(&LogMessage)) {
        DebugWrite(
            "Police Career native profile persistence could not be installed");
    }
    // FrontB is scheduled during boot. Install the ResourceFile hook
    // before the general gameplay-hook delay so CopPlayerFrontend.lzc can
    // join that exact native phase. Queuing a compressed frontend archive
    // after FrontB has completed leaves it pending in a retired allocator.
    m_careerComponent.LzcResourceLoaderInstalled() =
        m_careerComponent.LzcResourceLoader().Install(
            &LogMessage,
            &OnPoliceCareerIconResourceReady);
    // CARSFX controllers can be constructed during the initial world load,
    // before the delayed gameplay hooks are safe to install.
    // The stock CARSFX mixer route table has no player entry for the siren.
    // Injecting bit 17 into the construction mask reaches that missing route
    // and crashes in the native mixer pass, so keep the early mask hook
    // disabled. Player siren work must happen only after container setup.
    InstallCarSfxSirenBindHook();
    InstallCarSfxContainerRecorderHook();
    Sleep(kInitializationDelayMs);
    // Wine can establish the process working directory shortly after ASI
    // loading. Reload here so relative INI/log paths use the final game CWD.
    LoadConfiguration();
    ValidateRacerHeatCapability();
    DebugWrite("initialization delay complete; configuration reloaded");
    if (!m_config.m_bEnabled) {
        DebugWrite("disabled in CopPlayerAlly.ini");
        return 0;
    }
    InstallCarSfxSirenBindHook();
    InstallCarSfxContainerRecorderHook();
    if (m_config.m_bPoliceCareerMenuEnabled) {
        if (!m_careerComponent.PoliceCareerMenu().Register(
                m_careerComponent.MainMenuFramework(),
                m_careerComponent.IconScrollerMenuFramework(),
                m_careerComponent.PoliceCareerProfile(),
                m_careerComponent.FrontendCareer(),
                &LogMessage) ||
            !m_careerComponent.MainMenuFramework().Install(
                &LogMessage,
                &EnsurePoliceCareerIconResource) ||
            !m_careerComponent.IconScrollerMenuFramework().Install(
                &LogMessage)) {
            DebugWrite(
                "Police Career main-menu entry could not be installed");
        }
    }
    InstallFEPackageStartupHook();
    InstallCarSelectRefreshHook();
    InstallCarSelectNotifyHook();
    if (m_config.m_bPoliceCareerMenuEnabled && m_config.m_bPoliceFleetEnabled &&
        m_hooks.m_bFEPackageStartupInstalled && m_hooks.m_bCarSelectRefreshInstalled &&
        m_hooks.m_bCarSelectNotifyInstalled)
        cpa::career::CPoliceGarage::Install(m_careerComponent.PoliceCareerMenu(),
            m_careerComponent.PoliceCareerProfile(), m_careerComponent.FrontendCareer(), &LogMessage);
    if (!InstallFindInterfaceHook()) return 0;
    if (!InstallCopManagerUpdateHook()) return 0;
    if (!InstallPursuitSupportRequestHook()) return 0;
    if (!InstallCopManagerAddVehicleHook()) return 0;
    InstallSoundAiSyncPursuitHook();
    InstallSoundAiUpdateVoiceActorsHook();
    if (!InstallSoundAiUpdatePoliceVehiclesHook()) return 0;
    DebugWrite(
        "direct PlayerCar native police-pursuit architecture enabled");
    InstallHudPackageLoadHook();
    if (!InstallHudTickHook()) return 0;
    SPolicePlayerCoreCapabilities coreCapabilities{};
    coreCapabilities.m_bFindInterface =
        m_hooks.m_bFindInterfaceInstalled;
    coreCapabilities.m_bCopManagerUpdate =
        m_hooks.m_bCopManagerUpdateInstalled;
    coreCapabilities.m_bCopManagerAddVehicle =
        m_hooks.m_bCopManagerAddVehicleInstalled;
    coreCapabilities.m_bHudTick =
        m_hooks.m_pHudTick != nullptr;
    m_pursuitComponent.Lifecycle().SetCoreCapabilities(
        coreCapabilities);
    if (!m_pursuitComponent.Lifecycle().IsCoreReady()) {
        DebugWrite(
            "core police capability gate rejected partial "
            "PlayerCar integration");
        return 0;
    }
    DebugWrite(
        "core police capability gate ready");
    InstallMinimapTickHook();
    InstallArrestedRacerMinimapHook();
    InstallPoliceMinimapVisibilityHook();
    InstallRacerBustedUpdateRanksHook();
    InstallVehicleForceStopOffHook();
    InstallRacerDriveTaskArrestHook();
    InstallOffRoadPerpetratorGuard();
    InstallFinalAudioSnapshotHook();
    InstallSoundControlFlagHook();
    InstallNotifyRaceFinishedDetour();
    InstallKnockoutRacerDetour();
    m_pursuitComponent.State().m_bBarrierFilterSupported = cpa::nfs::CPlayerBarrierFilter::IsSupported();
    if (m_config.m_bIgnoreTrackBarriers && !m_pursuitComponent.State().m_bBarrierFilterSupported) {
        DebugWrite("player collision layout unavailable; track-barrier bypass disabled");
    }
    if (!cpa::nfs::CCameraBarrierFilter::Install(&CameraBarrierFilterEnabled)) {
        DebugWrite("camera collision adapters unavailable; camera barrier filtering disabled");
    }
    InstallSetCopGoalDetour();
    InstallScriptSpawnCopDetour();
    // The stock producer owns MusicFlow::Control. PlayerCar now supplies
    // the native pursuit inputs instead of replacing its output.
    InstallMusicFlowStopInteractiveDetour();
    InstallMusicFlowStartLicensedDetour();
    InstallEaxCopLostVisualHook();
    return 0;
}

}  // namespace cpa::runtime
