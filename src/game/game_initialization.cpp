#include "game/game.hpp"
#include "career/frontend/police_milestones.hpp"
#include "race/racer_catchup.hpp"
#include "race/racer_recovery.hpp"
#include "race/racer_tire_damage.hpp"
#include "pursuit/police_pursuit_intro.hpp"
#include "hud/race_results.hpp"
#include "frontend/pause_menu.hpp"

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
    pPursuit->RegisterActions();
    const bool nativeInputInstalled = pInput->Install();
    pPlatform->DebugWrite(nativeInputInstalled
        ? "native keyboard input events installed"
        : "native keyboard input events unavailable: signature mismatch or hook failure");
    pPlatform->DebugWrite(nativeInputInstalled && pActions->Install()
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
    pPlatform->DebugWrite(profile::kBuildId);
    if (!pPlatform->Configuration().m_bEnabled)
    {
        pPlatform->DebugWrite("disabled in CopPlayerAlly.ini");
        return false;
    }
    return true;
}

void CGame::InitializeCareerProfile()
{
    if (!pCareer->PoliceCareerProfile().Install(&CPlatformSystem::LogMessage))
    {
        pPlatform->DebugWrite("Police Career native profile persistence could not be installed");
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
    pPlatform->DebugWrite("initialization delay complete; configuration reloaded");
    if (!pPlatform->Configuration().m_bEnabled)
    {
        pPlatform->DebugWrite("disabled in CopPlayerAlly.ini");
        return false;
    }
    return true;
}

void CGame::InitializeFrontend()
{
    if (!pFrontend->PoliceCareerMenu().Register(
            pFrontend->MainMenuFramework(),
            pFrontend->IconScrollerMenuFramework(),
            pCareer->PoliceCareerProfile(),
            pCareer->FrontendCareer(),
            &CPlatformSystem::LogMessage
        ) || !pFrontend->MainMenuFramework().Install(
            &CPlatformSystem::LogMessage,
            &CPlatformSystem::EnsurePoliceCareerIconResource
        ) || !pFrontend->IconScrollerMenuFramework().Install(&CPlatformSystem::LogMessage))
    {
        pPlatform->DebugWrite("Police Career main-menu entry could not be installed");
    }
    pPlatform->HookInstaller().InstallFEPackageStartupHook();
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
    if (!pPlatform->Hooks().m_bFEPackageStartupInstalled || !pFrontend->InstallQuickRaceRoleOption())
    {
        pPlatform->LogMessage("Quick Race role option unavailable: native frontend signature or startup hook mismatch");
    }
    else
    {
        pPlatform->LogMessage("Quick Race role option installed in native Track_Options toggle list");
    }
    pPlatform->HookInstaller().InstallCarSelectRefreshHook();
    pPlatform->HookInstaller().InstallCarSelectNotifyHook();
    if (pPlatform->Hooks().m_bFEPackageStartupInstalled && pPlatform->Hooks().m_bCarSelectRefreshInstalled && pPlatform
        ->Hooks().m_bCarSelectNotifyInstalled)
    {
        pCareer->pGarage->Install(
            pFrontend->PoliceCareerMenu(),
            pCareer->PoliceCareerProfile(),
            pCareer->FrontendCareer(),
            &CPlatformSystem::LogMessage
        );
    }
}

bool CGame::InitializePursuit()
{
    if (!pPlatform->HookInstaller().InstallFindInterfaceHook())
    {
        return false;
    }
    if (!pPlatform->HookInstaller().InstallCopManagerUpdateHook())
    {
        return false;
    }
    if (!pPlatform->HookInstaller().InstallPursuitSupportRequestHook())
    {
        return false;
    }
    if (!pPlatform->HookInstaller().InstallCopManagerAddVehicleHook())
    {
        return false;
    }
    return true;
}

bool CGame::InitializePoliceSpeech()
{
    pPlatform->HookInstaller().InstallSoundAiSyncPursuitHook();
    pPlatform->HookInstaller().InstallSoundAiUpdateVoiceActorsHook();
    if (!pPlatform->HookInstaller().InstallSoundAiUpdatePoliceVehiclesHook())
    {
        return false;
    }
    pPlatform->DebugWrite("direct PlayerCar native police-pursuit architecture enabled");
    return true;
}

bool CGame::InitializeHud()
{
    pPlatform->HookInstaller().InstallHudPackageLoadHook();
    if (!pPlatform->HookInstaller().InstallHudTickHook())
    {
        return false;
    }
    return true;
}

bool CGame::InitializePlayer()
{
    SPolicePlayerCoreCapabilities coreCapabilities{};
    coreCapabilities.m_bFindInterface = pPlatform->Hooks().m_bFindInterfaceInstalled;
    coreCapabilities.m_bCopManagerUpdate = pPlatform->Hooks().m_bCopManagerUpdateInstalled;
    coreCapabilities.m_bCopManagerAddVehicle = pPlatform->Hooks().m_bCopManagerAddVehicleInstalled;
    coreCapabilities.m_bHudTick = pPlatform->Hooks().m_pHudTick != nullptr;
    pPlayer->Lifecycle().SetCoreCapabilities(coreCapabilities);
    if (!pPlayer->Lifecycle().IsCoreReady())
    {
        pPlatform->DebugWrite("core police capability gate rejected partial " "PlayerCar integration");
        return false;
    }
    pPlatform->DebugWrite("core police capability gate ready");
    return true;
}

void CGame::InitializeMinimap()
{
    pPlatform->HookInstaller().InstallMinimapTickHook();
    pPlatform->HookInstaller().InstallArrestedRacerMinimapHook();
    pPlatform->HookInstaller().InstallPoliceMinimapVisibilityHook();
}

void CGame::InitializeRaceVehicles()
{
    pPlatform->HookInstaller().InstallRacerBustedUpdateRanksHook();
    pPlatform->HookInstaller().InstallVehicleForceStopOffHook();
    pPlatform->HookInstaller().InstallRacerDriveTaskArrestHook();
    pPlatform->DebugWrite(
        nfs::RacerTireDamage::Install()
            ? "damaged racer tires retain native full physics"
            : "racer tire physics profile mismatch or patch failure"
    );
    pPlatform->DebugWrite(
        nfs::RacerCatchup::Install()
            ? "police race catch-up skill corrections disabled"
            : "racer catch-up profile mismatch or patch failure; native behavior retained where unpatched"
    );
    pPlatform->HookInstaller().InstallOffRoadPerpetratorGuard();
    pPlatform->DebugWrite(
        nfs::RacerRecovery::Install()
            ? "recovering AI racers use one-second native arrest progression"
            : "recovery arrest hook unsupported; native behavior retained"
    );
}

void CGame::InitializeAudioUpdates()
{
    pPlatform->InstallFinalAudioSnapshotHook();
    pPlatform->HookInstaller().InstallSoundControlFlagHook();
}

void CGame::InitializeRaceCompletion()
{
    pPlatform->HookInstaller().InstallNotifyRaceFinishedDetour();
    pPlatform->HookInstaller().InstallKnockoutRacerDetour();
}

void CGame::InitializePhysics()
{
    pPursuit->SetBarrierFilterSupported(pPhysics->pPlayerBarriers->IsSupported());
    if (pPlatform->Configuration().m_bIgnoreTrackBarriers && !pPursuit->IsBarrierFilterSupported())
    {
        pPlatform->DebugWrite("player collision layout unavailable; track-barrier bypass disabled");
    }
    if (!pPhysics->pCameraBarriers->Install(&CPlatformSystem::CameraBarrierFilterEnabled))
    {
        pPlatform->DebugWrite("camera collision adapters unavailable; camera barrier filtering disabled");
    }
}

void CGame::InitializePoliceAI()
{
    pPlatform->HookInstaller().InstallSetCopGoalDetour();
    pPlatform->HookInstaller().InstallScriptSpawnCopDetour();
}

void CGame::InitializePursuitMusic()
{
    // The stock producer owns MusicFlow::Control. PlayerCar now supplies
    // the native pursuit inputs instead of replacing its output.
    pPlatform->HookInstaller().InstallMusicFlowStopInteractiveDetour();
    pPlatform->HookInstaller().InstallMusicFlowStartLicensedDetour();
    pPlatform->HookInstaller().InstallEaxCopLostVisualHook();
}
} // namespace cpa
