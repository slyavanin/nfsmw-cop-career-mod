#include "game/game.hpp"
#include "career/frontend/police_milestones.hpp"
#include "race/racer_catchup.hpp"
#include "race/racer_recovery.hpp"
#include "race/racer_tire_damage.hpp"
#include "pursuit/police_pursuit_intro.hpp"
#include "race/frontend/race_results.hpp"
#include "ui/frontend/pause_menu.hpp"

#include "platform/mw05/executable_profile.hpp"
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
    pPlatform->WriteDebug(pEquipmentShop->Install()
        ? "Equipment customization category installed"
        : "Equipment customization unavailable: native contract or persistence hook rejected");
    pPursuit->RegisterActions();
    pWeapons->RegisterActions();
    const bool nativeInputInstalled = pInput->Install();
    pPlatform->WriteDebug(nativeInputInstalled
        ? "native keyboard input events installed"
        : "native keyboard input events unavailable: signature mismatch or hook failure");
    pPlatform->WriteDebug(nativeInputInstalled && pActions->Install()
        ? "native mapped action events installed"
        : "native mapped action events unavailable: signature mismatch or hook failure");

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
    pPlatform->pMemory->Initialize(GetModuleHandleA(nullptr));
    pPlatform->LoadConfiguration();
    pPlatform->ValidateRacerHeatCapability();
    pPlatform->WriteDebug(profile::kBuildId);
    if (!pPlatform->GetConfiguration().m_bEnabled)
    {
        pPlatform->WriteDebug("disabled in CopPlayerAlly.ini");
        return false;
    }
    return true;
}

void CGame::InitializeCareerProfile()
{
    if (!pCareer->GetPoliceCareerProfile().Install(&CPlatformSystem::LogMessage))
    {
        pPlatform->WriteDebug("Police Career native profile persistence could not be installed");
    }
}

void CGame::InitializeResources()
{
    // FrontB is scheduled during boot. Install the ResourceFile hook
    // before the general gameplay-hook delay so CopPlayerFrontend.lzc can
    // join that exact native phase. Queuing a compressed frontend archive
    // after FrontB has completed leaves it pending in a retired allocator.
    pResources->Install(&CPlatformSystem::LogMessage, &CPlatformSystem::OnPoliceCareerIconResourceCompleted);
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
    pPlatform->WriteDebug("initialization delay complete; configuration reloaded");
    if (!pPlatform->GetConfiguration().m_bEnabled)
    {
        pPlatform->WriteDebug("disabled in CopPlayerAlly.ini");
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
            &CPlatformSystem::LogMessage
        ) || !pUI->pFrontend->GetMainMenuFramework().Install(
            &CPlatformSystem::LogMessage,
            &CPlatformSystem::EnsurePoliceCareerIconResource
        ) || !pUI->pFrontend->GetIconScrollerMenuFramework().Install(&CPlatformSystem::LogMessage))
    {
        pPlatform->WriteDebug("Police Career main-menu entry could not be installed");
    }
    pPlatform->GetHookInstaller().InstallFEPackageStartupHook();
    if (!PolicePursuitIntro::Install())
    {
        pPlatform->LogMessage("Police pursuit intro unavailable: native camera signature mismatch");
    }
    if (!career::InstallPoliceMilestones())
    {
        pPlatform->LogMessage("Police milestones unavailable: native menu signature mismatch");
    }
    if (!nfs::InstallPolicePauseMenu())
    {
        pPlatform->LogMessage("Police pause menu unavailable: native menu signature mismatch");
    }
    if (!nfs::RaceResultsScreen::InstallObserver())
    {
        pPlatform->LogMessage("Police race results unavailable: native refresh signature mismatch");
    }
    if (!pPlatform->GetHooks().m_bFEPackageStartupInstalled || !pRace->InstallQuickRaceRoleOption())
    {
        pPlatform->LogMessage("Quick Race role option unavailable: native frontend signature or startup hook mismatch");
    }
    else
    {
        pPlatform->LogMessage("Quick Race role option installed in native Track_Options toggle list");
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
            &CPlatformSystem::LogMessage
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
    pPlatform->WriteDebug("direct PlayerCar native police-pursuit architecture enabled");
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
        pPlatform->WriteDebug("core police capability gate rejected partial " "PlayerCar integration");
        return false;
    }
    pPlatform->WriteDebug("core police capability gate ready");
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
    pPlatform->GetHookInstaller().InstallRacerBustedUpdateRanksHook();
    pPlatform->GetHookInstaller().InstallVehicleForceStopOffHook();
    pPlatform->GetHookInstaller().InstallRacerDriveTaskArrestHook();
    pPlatform->WriteDebug(
        nfs::RacerTireDamage::Install()
            ? "damaged racer physics and suspension adapter installed"
            : "racer tire physics profile mismatch or patch failure"
    );
    pPlatform->WriteDebug(
        nfs::RacerCatchup::Install()
            ? "police race catch-up skill corrections disabled"
            : "racer catch-up profile mismatch or patch failure; native behavior retained where unpatched"
    );
    pPlatform->GetHookInstaller().InstallOffRoadPerpetratorGuard();
    pPlatform->WriteDebug(
        nfs::RacerRecovery::Install()
            ? "recovering AI racers use one-second native arrest progression"
            : "recovery arrest hook unsupported; native behavior retained"
    );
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
        pPlatform->WriteDebug("player collision layout unavailable; track-barrier bypass disabled");
    }
    if (!pPhysics->pCameraBarriers->Install(&CPlatformSystem::IsCameraBarrierFilterEnabled))
    {
        pPlatform->WriteDebug("camera collision adapters unavailable; camera barrier filtering disabled");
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
