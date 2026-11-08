#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Addresses.h>
#include "game/game.hpp"
#include "platform/logger.hpp"
#include "career/frontend/police_milestones.hpp"
#include "race/racer_catchup.hpp"
#include "race/racer_recovery.hpp"
#include "race/racer_tire_damage.hpp"
#include "race/racer_spike_avoidance.hpp"
#include "pursuit/police_pursuit_intro.hpp"
#include "race/frontend/race_results.hpp"
#include "ui/frontend/pause_menu.hpp"

#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>
#include "platform/runtime_constants.hpp"

namespace cpa
{
using namespace runtime;

DWORD CGame::Initialize()
{
    if (!InitializePlatform())
    {
        return 0;
    }
    InitializeCareerProfile();
    InitializeResources();
    InitializeVehicleAudio();

    Sleep(kInitializationDelayMs);
    if (!ReloadConfigurationAfterStartup())
    {
        return 0;
    }
    // Retry the early audio hooks after startup, before installing gameplay hooks.
    InitializeVehicleAudio();
    InitializeFrontend();
    if (pEquipmentShop->Install())
    {
        NFSLog("Equipment customization category installed");
    }
    else
    {
        NFSLogWarning("Equipment customization unavailable: native contract or persistence hook rejected");
    }
    pPursuit->RegisterActions();
    pWeapons->RegisterActions();
    const bool nativeInputInstalled = pInput->Install();
    if (nativeInputInstalled)
    {
        NFSLog("native keyboard input events installed");
    }
    else
    {
        NFSLogWarning("native keyboard input events unavailable: signature mismatch or hook failure");
    }
    if (nativeInputInstalled && pActions->Install())
    {
        NFSLog("native mapped action events installed");
    }
    else
    {
        NFSLogWarning("native mapped action events unavailable: signature mismatch or hook failure");
    }

    // Required systems initialize in native dependency order. Stop on the first
    // failure; optional hooks below are installed only after the player gate.
    if (!InitializePursuit() || !InitializePoliceSpeech() || !InitializeHud() || !InitializePlayer())
    {
        return 0;
    }
    InitializeMinimap();
    InitializeRaceVehicles();
    InitializeAudioUpdates();
    InitializeRaceCompletion();
    InitializePhysics();
    InitializePoliceAI();
    InitializePursuitMusic();
    return 0;
}

bool CGame::InitializePlatform()
{
    pPlatform->pMemory->Initialize(GetModuleHandleA(nullptr), mw05::address::PreferredImageBase);
    pPlatform->LoadConfiguration();
    pPlatform->ValidateRacerHeatCapability();
    NFSLogAlways(mw05::profile::kBuildId);
    if (!pPlatform->GetConfiguration().m_bEnabled)
    {
        NFSLog("disabled in CopPlayerAlly.ini");
        return false;
    }
    return true;
}

void CGame::InitializeCareerProfile()
{
    if (!pCareer->GetPoliceCareerProfile().Install(&NFSLog))
    {
        NFSLogError("Police Career native profile persistence could not be installed");
    }
}

void CGame::InitializeResources()
{
    // FrontB is scheduled during boot. Install the ResourceFile hook
    // before the general gameplay-hook delay so CopPlayerFrontend.lzc can
    // join that exact native phase. Queuing a compressed frontend archive
    // after FrontB has completed leaves it pending in a retired allocator.
    pResources->Install(&NFSLog, &CPlatformSystem::OnPoliceCareerIconResourceCompleted);
}

void CGame::InitializeVehicleAudio()
{
    // CARSFX controllers can be constructed during the initial world load,
    // before the delayed gameplay hooks are safe to install.
    // The stock CARSFX mixer route table has no player entry for the siren.
    // Injecting bit 17 into the construction mask reaches that missing route
    // and crashes in the native mixer pass, so keep the early mask hook
    // disabled. Player siren work must happen only after container setup.
    pPlatform->InstallCarSfxSirenBindHook();
    pPlatform->InstallCarSfxContainerRecorderHook();
}

bool CGame::ReloadConfigurationAfterStartup()
{
    // Wine can establish the process working directory shortly after ASI
    // loading. Reload here so relative INI/log paths use the final game CWD.
    pPlatform->LoadConfiguration();
    pPlatform->ValidateRacerHeatCapability();
    NFSLog("initialization delay complete; configuration reloaded");
    if (!pPlatform->GetConfiguration().m_bEnabled)
    {
        NFSLog("disabled in CopPlayerAlly.ini");
        return false;
    }
    return true;
}

void CGame::InitializeFrontend()
{
    if (!pCareer->GetPoliceCareerMenu().Register(
            pUI->pFrontend->GetMainMenuFramework(),
            pUI->pFrontend->GetIconScrollerMenuFramework(),
            pCareer->GetPoliceCareerProfile(),
            pCareer->GetFrontendCareer(),
            &NFSLog
        ) || !pUI->pFrontend->GetMainMenuFramework().Install(
            &NFSLog,
            &CPlatformSystem::EnsurePoliceCareerIconResource
        ) || !pUI->pFrontend->GetIconScrollerMenuFramework().Install(&NFSLog))
    {
        NFSLogError("Police Career main-menu entry could not be installed");
    }
    pPlatform->GetHookInstaller().InstallFEPackageStartupHook();
    if (!PolicePursuitIntro::Install())
    {
        NFSLogWarning("Police pursuit intro unavailable: native camera signature mismatch");
    }
    if (!career::InstallPoliceMilestones())
    {
        NFSLogWarning("Police milestones unavailable: native menu signature mismatch");
    }
    if (!nfs::InstallPolicePauseMenu())
    {
        NFSLogWarning("Police pause menu unavailable: native menu signature mismatch");
    }
    if (!nfs::RaceResultsScreen::InstallObserver())
    {
        NFSLogWarning("Police race results unavailable: native refresh signature mismatch");
    }
    if (!pPlatform->GetHooks().m_bFEPackageStartupInstalled || !pRace->InstallQuickRaceRoleOption())
    {
        NFSLogWarning("Quick Race role option unavailable: native frontend signature or startup hook mismatch");
    }
    else
    {
        NFSLog("Quick Race role option installed in native Track_Options toggle list");
    }
    pPlatform->GetHookInstaller().InstallCarSelectRefreshHook();
    pPlatform->GetHookInstaller().InstallCarSelectNotifyHook();
    if (pPlatform->GetHooks().m_bFEPackageStartupInstalled && pPlatform->GetHooks().m_bCarSelectRefreshInstalled && pPlatform
        ->GetHooks().m_bCarSelectNotifyInstalled)
    {
        pCareer->pGarage->Install(
            pCareer->GetPoliceCareerMenu(),
            pCareer->GetPoliceCareerProfile(),
            pCareer->GetFrontendCareer(),
            &NFSLog
        );
    }
}

bool CGame::InitializePursuit()
{
    if (!pPlatform->GetHookInstaller().InstallFindInterfaceHook())
    {
        return false;
    }
    if (!pPlatform->GetHookInstaller().InstallCopManagerUpdateHook())
    {
        return false;
    }
    if (!pPlatform->GetHookInstaller().InstallPursuitSupportRequestHook())
    {
        return false;
    }
    // An unsupported placement hook disables only player roadblock equipment.
    pPlatform->GetHookInstaller().InstallRoadblockPlacementHooks();
    if (!pPlatform->GetHookInstaller().InstallCopManagerAddVehicleHook())
    {
        return false;
    }
    return true;
}

bool CGame::InitializePoliceSpeech()
{
    pPlatform->GetHookInstaller().InstallSoundAiSyncPursuitHook();
    pPlatform->GetHookInstaller().InstallSoundAiUpdateVoiceActorsHook();
    if (!pPlatform->GetHookInstaller().InstallSoundAiUpdatePoliceVehiclesHook())
    {
        return false;
    }
    NFSLog("direct PlayerCar native police-pursuit architecture enabled");
    return true;
}

bool CGame::InitializeHud()
{
    pPlatform->GetHookInstaller().InstallHudPackageLoadHook();
    if (!pPlatform->GetHookInstaller().InstallHudTickHook())
    {
        return false;
    }
    return true;
}

bool CGame::InitializePlayer()
{
    SPolicePlayerCoreCapabilities coreCapabilities{};
    coreCapabilities.m_bFindInterface = pPlatform->GetHooks().m_bFindInterfaceInstalled;
    coreCapabilities.m_bCopManagerUpdate = pPlatform->GetHooks().m_bCopManagerUpdateInstalled;
    coreCapabilities.m_bCopManagerAddVehicle = pPlatform->GetHooks().m_bCopManagerAddVehicleInstalled;
    coreCapabilities.m_bHudTick = pPlatform->GetHooks().m_pHudTick != nullptr;
    pPlayer->GetLifecycle().SetCoreCapabilities(coreCapabilities);
    if (!pPlayer->GetLifecycle().IsCoreReady())
    {
        NFSLogError("core police capability gate rejected partial " "PlayerCar integration");
        return false;
    }
    NFSLog("core police capability gate ready");
    return true;
}

void CGame::InitializeMinimap()
{
    pPlatform->GetHookInstaller().InstallMinimapTickHook();
    pPlatform->GetHookInstaller().InstallArrestedRacerMinimapHook();
    pPlatform->GetHookInstaller().InstallPoliceMinimapVisibilityHook();
}

void CGame::InitializeRaceVehicles()
{
    if (nfs::RacerSpikeAvoidance::Install())
        NFSLog("racer spike-strip avoidance installed");
    else
        NFSLogWarning("racer spike-strip avoidance profile mismatch or patch failure");
    pPlatform->GetHookInstaller().InstallRacerBustedUpdateRanksHook();
    pPlatform->GetHookInstaller().InstallVehicleForceStopOffHook();
    pPlatform->GetHookInstaller().InstallRacerDriveTaskArrestHook();
    if (nfs::RacerTireDamage::Install())
    {
        NFSLog("damaged racer physics and suspension adapter installed");
    }
    else
    {
        NFSLogWarning("racer tire physics profile mismatch or patch failure");
    }
    if (nfs::RacerCatchup::Install())
    {
        NFSLog("police race catch-up skill corrections disabled");
    }
    else
    {
        NFSLogWarning("racer catch-up profile mismatch or patch failure; native behavior retained where unpatched");
    }
    pPlatform->GetHookInstaller().InstallOffRoadPerpetratorGuard();
    if (nfs::RacerRecovery::Install())
    {
        NFSLog("recovering AI racers use one-second native arrest progression");
    }
    else
    {
        NFSLogWarning("recovery arrest hook unsupported; native behavior retained");
    }
}

void CGame::InitializeAudioUpdates()
{
    pPlatform->InstallFinalAudioSnapshotHook();
    pPlatform->GetHookInstaller().InstallSoundControlFlagHook();
}

void CGame::InitializeRaceCompletion()
{
    pPlatform->GetHookInstaller().InstallNotifyRaceFinishedDetour();
    pPlatform->GetHookInstaller().InstallKnockoutRacerDetour();
}

void CGame::InitializePhysics()
{
    pPursuit->SetBarrierFilterSupported(pPhysics->pPlayerBarriers->IsSupported());
    if (pPlatform->GetConfiguration().m_bIgnoreTrackBarriers && !pPursuit->IsBarrierFilterSupported())
    {
        NFSLogWarning("player collision layout unavailable; track-barrier bypass disabled");
    }
    if (!pPhysics->pCameraBarriers->Install(&CPlatformSystem::IsCameraBarrierFilterEnabled))
    {
        NFSLogWarning("camera collision adapters unavailable; camera barrier filtering disabled");
    }
}

void CGame::InitializePoliceAI()
{
    pPlatform->GetHookInstaller().InstallStartCopPursuitDetour();
    pPlatform->GetHookInstaller().InstallScriptSpawnCopDetour();
}

void CGame::InitializePursuitMusic()
{
    // The stock producer owns MusicFlow::Control. PlayerCar now supplies
    // the native pursuit inputs instead of replacing its output.
    pPlatform->GetHookInstaller().InstallMusicFlowStopInteractiveDetour();
    pPlatform->GetHookInstaller().InstallMusicFlowStartLicensedDetour();
    pPlatform->GetHookInstaller().InstallEaxCopLostVisualHook();
}
} // namespace cpa
