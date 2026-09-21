#include "career/frontend/police_milestones.hpp"
#include "hud/hud_system.hpp"
#include "game/game.hpp"
#include "platform/mw05/types.hpp"

#include "audio/sound_system.hpp"
#include "pursuit/backup/backup_component.hpp"
#include "career/career_system.hpp"
#include "career/frontend/police_garage.hpp"
#include "platform/code_patch.hpp"
#include "core/numeric_constants.hpp"
#include "platform/platform_constants.hpp"
#include "platform/game_memory.hpp"
#include "platform/logger.hpp"
#include "game/game_hooks.hpp"
#include "game/police_hook_state.hpp"
#include "hud/hud_constants.hpp"
#include "frontend/feng_package.hpp"
#include "hud/hud_minimap.hpp"
#include "hud/hud_widgets.hpp"
#include "platform/mw05/constants.hpp"
#include "platform/mw05/native.hpp"
#include "pursuit/perpetrator.hpp"
#include "pursuit/pursuit.hpp"
#include "vehicle/vehicle.hpp"
#include "audio/vehicle_audio.hpp"
#include "pursuit/pursuit_system.hpp"
#include "pursuit/targeting_component.hpp"
#include "pursuit/pursuit_target.hpp"
#include "race/race_system.hpp"
#include "game/police_configuration.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace cpa::runtime
{
using PursuitTargetContext = PursuitTarget;
using nfs::CHudMinimap;
using nfs::CHudWidgetArray;
using nfs::IPursuitView;
using nfs::ISimableView;
using nfs::IVehicleView;
using nfs::PursuitStatus;

using namespace cpa::hooks;

void CHudSystem::OnMinimapUpdatePolice(native::HudMinimap* minimap, native::IVehicle* vehicle)
{
    GetMinimap(minimap).UpdatePoliceVehicle(vehicle, Hud().GetState().m_bPoliceMinimapEnabled);
}

bool CHudSystem::OnMinimapRacerIsActive(native::IVehicle* vehicle)
{
    if (!g_pGame->pVehicles->GetVehicle(vehicle).IsActive())
    {
        return false;
    }
    if (!Hud().GetState().m_bPoliceMinimapEnabled)
    {
        return true;
    }
    const bool visible = g_pGame->pPursuit->pTargeting->IsRacerDetected(vehicle);
    if (g_pGame->pVehicles->GetVehicle(vehicle).GetSimable().GetNativeObject() == g_pGame->pPlayer->Session().
        activeTarget)
    {
        const DWORD now = GetTickCount();
        if (now - m_lastMinimapLogAt >= kMinimapDiagnosticIntervalMs)
        {
            m_lastMinimapLogAt = now;
            static constexpr std::size_t kLineCapacity = 160;
            char line[kLineCapacity]{};
            wsprintfA(
                line,
                "minimap target visibility: vehicle=%p directView=%d marker=%s",
                vehicle,
                visible ? 1 : 0,
                visible ? "shown" : "hidden"
            );
            g_pGame->pPlatform->LogMessage(line);
        }
    }
    return visible;
}

void CHudSystem::SetPolicePlayerMinimapClassification(bool enabled)
{
    if (!m_hud.SetPoliceMinimapEnabled(enabled))
    {
        return;
    }
    g_pGame->pPlatform->LogMessage(
        enabled ? "local player minimap marker styled as police" : "normal player minimap marker restored"
    );
}

void CHudSystem::OnHudTick(native::HudWidgetArray* self, std::uint32_t argument1, std::uint32_t argument2)
{
    g_pGame->RefreshWorld();
    auto hud = GetWidgets(self);
    TryActivatePendingPoliceHud();
    InstallAbilityKeyPatches();
    g_pGame->pPursuit->UpdateController();
    g_pGame->pSound->UpdatePoliceSirenBackingState();
    g_pGame->pSound->UpdatePlayerSirenMixer();
    UpdateNativePolicePursuitBoardModel(hud);
    g_pGame->pPlatform->Hooks().m_pHudTick(self, argument1, argument2);
    g_pGame->RefreshWorld();
    g_pGame->pPhone->Update();
    // The stock HUD dispatcher looks up the local player's pursuit. Bind
    // the board back to the focused AI racer's pursuit after that pass too;
    // the corrected model is then consumed at the start of the next frame.
    UpdateNativePolicePursuitBoardModel(hud);
    // The stock tick may begin a world transition (or switch an active race
    // to STANDINGS) and then stop ticking this widget. Perform the complete
    // inactive transition now; waiting for a next frame can leave the old
    // AIPursuit referenced by PlayerCar and SoundAI indefinitely.
    if (!g_pGame->pPursuit->PolicePlayerMode(nullptr, nullptr) || !g_pGame->pWorld->IsAvailable())
    {
        InterlockedExchange(&g_pGame->pPursuit->State().m_bPoliceRuntimeActive, 0L);
        g_pGame->pPursuit->UpdateController();
    }
    // A completed race can switch to STANDINGS inside the stock tick. There
    // may be no next HUD tick, so apply the new inactive state immediately.
    g_pGame->pSound->UpdatePlayerSirenMixer();
    const DWORD panelNow = GetTickCount();
    if (m_racePanelTick && g_pGame->pRace->PoliceArrestRaceActive() && !g_pGame->pSound->IsGameAudioPaused())
    {
        m_racePanelElapsed += panelNow - m_racePanelTick;
    }
    m_racePanelTick = panelNow;
    // Apply after the stock tick so a local-player pursuit writer cannot
    // restore BUSTED/EVADE values during this HUD pass.
    ApplyPursuitHud(hud);
    if (!hud.IsPresentationEnabled())
    {
        // Native camera visibility is authoritative. Do this after all police
        // writers, otherwise they can reveal their overlays again this frame.
        m_hud.HideCustomTargetPanel();
        hud.GetPursuitBoard().SetMilestones({});
        hud.GetGenericMessage().HideText();
        g_pGame->pRace->ShowPendingPostRaceResults(hud);
        return;
    }
    if (g_pGame->pFrontend->PoliceCareerMenu().HasActivePoliceCareer() && (
            g_pGame->pWorld->IsAvailable() || g_pGame->pRace->State().m_bPostRaceResultsPending))
    {
        if (m_hud.ShowArrestExperience(hud))
        {
            return;
        }
    }
    else
    {
        m_hud.ClearArrestExperience();
    }
    // This must remain the final operation. EShowResults synchronously
    // replaces the frontend package, invalidating the current HUD object.
    g_pGame->pRace->ShowPendingPostRaceResults(hud);
}

void* CHudSystem::OnHudPackageLoad(void* manager, const char* packageName, std::uint32_t category)
{
    const bool singleRaceHud = packageName && lstrcmpiA(packageName, "HUD_SingleRace.fng") == 0;
    if (singleRaceHud)
    {
        g_pGame->pPlatform->LogMessage("loading stock HUD_SingleRace.fng at native constructor callsite");
    }
    void* const stockPackage = nfs::CFEngPackage(packageName).Load(manager, category);
    if (!singleRaceHud)
    {
        return stockPackage;
    }
    if (!stockPackage)
    {
        g_pGame->pPlatform->LogMessage("stock HUD_SingleRace.fng load returned null; " "custom panel skipped");
        return nullptr;
    }
    if (g_pGame->pPlatform->Configuration().m_bEnabled && g_pGame->pPlayer->HasPoliceRole() && g_pGame->pRace->
        GetStatus().GetPlayMode() == nfs::eRPM_Racing && !g_pGame->pRace->UsesStandardRacerRules())
    {
        m_hud.SuppressStockRaceBoard();
    }
    g_pGame->pPlatform->LogMessage("stock HUD_SingleRace.fng loaded; loading custom overlay");

    auto policeHud = g_pGame->pFrontend->GetPackage("CopPlayerHUD.fng");
    if (policeHud.IsLoaded())
    {
        g_pGame->pPlatform->LogMessage("CopPlayerHUD.fng already active beside HUD_SingleRace");
        return stockPackage;
    }

    if (g_pGame->pResources->IsInstalled() && !g_pGame->pResources->IsPoliceHudReady())
    {
        g_pGame->pResources->EnsurePoliceHudQueued();
        if (!g_pGame->pResources->IsPoliceHudReady())
        {
            m_pendingPoliceHudManager = manager;
            m_pendingPoliceHudCategory = game::hud::ResourceCategory;
            if (!m_policeHudDeferredLogged)
            {
                g_pGame->pPlatform->LogMessage(
                    "CopPlayerHUD.fng activation deferred until " "standalone LZC completes"
                );
                m_policeHudDeferredLogged = true;
            }
            return stockPackage;
        }
    }

    const bool policePackage = ActivatePoliceHudPackage(manager, game::hud::ResourceCategory);
    g_pGame->pPlatform->LogMessage(
        policePackage
            ? "CopPlayerHUD.fng loaded beside HUD_SingleRace.fng"
            : "failed to load CopPlayerHUD.fng beside HUD_SingleRace.fng"
    );
    return stockPackage;
}

void CHudSystem::OnMinimapTick(native::HudMinimap* self, void* player)
{
    m_hudState.m_bInsideMinimapTick = true;
    g_pGame->pPlatform->Hooks().m_pMinimapTick(self, player);

    // Keep the native local-player route intact. HudMinimap owns dedicated
    // PLAYERCARINDICATOR objects at +0x90/+0x94; they are not part of the
    // generic AI-cop marker array. Recolor those objects after the stock
    // tick instead of trying to route PlayerCar through an AI marker slot.
    auto minimap = GetMinimap(self);
    ApplyPolicePlayerMinimapStyle(minimap);
    m_hudState.m_bInsideMinimapTick = false;
}

void CHudSystem::ApplyPolicePlayerMinimapStyle(CHudMinimap& minimap)
{
    const bool styledMarker = m_hud.ApplyPoliceMinimapStyle(
        minimap,
        g_pGame->pSound->PolicePlayerEmergencyEquipmentActive()
    );
    if (styledMarker && !m_hud.GetState().m_bMinimapStyleLogged)
    {
        g_pGame->pPlatform->LogMessage("dedicated local-player minimap marker recolored as police");
        m_hud.GetState().m_bMinimapStyleLogged = true;
    }
}

void CHudSystem::LogFocusedTarget(const PursuitTargetContext* target)
{
    if (!target)
    {
        m_hud.GetState().m_pLastDebugTarget = nullptr;
        return;
    }
    const char* vehicleName = g_pGame->pVehicles->GetVehicle(target->vehicle).GetVehicleName();
    if (!vehicleName || !*vehicleName)
    {
        vehicleName = "RACER";
    }

    if (target->simable != m_hud.GetState().m_pLastDebugTarget)
    {
        static constexpr std::size_t kLineCapacity = 224;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "target: raceIndex=%ld car=%.32s simable=%p ai=%p " "pursuit=%p vtable=%p nativeTarget=%p "
            "assignedCops=%ld nativeCops=%ld cooldownSeconds=%ld " "sight=%ld",
            target->raceIndex + 1,
            vehicleName,
            target->simable,
            target->vehicleAi,
            target->pursuit,
            g_pGame->pPlatform->pMemory->IsReadable(target->pursuit)
                ? *reinterpret_cast<void**>(target->pursuit)
                : nullptr,
            g_pGame->pAI->GetTarget(g_pGame->pAI->GetPursuit(target->pursuit).GetTarget().GetNativeObject()).
                     GetSimable(),
            target->assignedCops,
            target->nativeCopCount,
            static_cast<int>(target->cooldownSecondsRemaining + numeric::PositiveIntegerRoundingBias),
            target->inSight ? 1 : 0
        );
        g_pGame->pPlatform->LogMessage(line);
        m_hud.GetState().m_pLastDebugTarget = target->simable;
    }
}

bool CHudSystem::BuildPoliceHudPanelText(char* text, int textCapacity, PursuitTargetContext** displayedTarget)
{
    if (!text || textCapacity <= 0)
    {
        return false;
    }
    text[0] = '\0';
    const bool policeRaceActive = g_pGame->pRace->Race().GetRules().IsActive();
    if (g_pGame->pPlayer->Session().IsActive() && !g_pGame->pPursuit->PlayerPursuitPresentationActive() && !
        policeRaceActive)
    {
        if (displayedTarget)
        {
            *displayedTarget = nullptr;
        }
        return false;
    }

    native::ISimable* targetSimable = nullptr;
    if (g_pGame->pPlayer->Session().IsActive())
    {
        targetSimable = g_pGame->pPlayer->Session().activeTarget;
    }
    else if (g_pGame->pPlayer->Session().IsJoining())
    {
        targetSimable = g_pGame->pPlayer->Session().candidateTarget;
    }
    else if (g_pGame->pPlayer->Session().HasJoinFailed())
    {
        targetSimable = g_pGame->pPlayer->Session().candidateTarget;
    }
    else if (g_pGame->pPursuit->Pursuit().GetDetection().m_pAcceptedOffender)
    {
        targetSimable = g_pGame->pPursuit->Pursuit().GetDetection().m_pAcceptedOffender;
    }
    else if (g_pGame->pPursuit->Pursuit().GetDetection().m_pSpeedingCandidate)
    {
        targetSimable = g_pGame->pPursuit->Pursuit().GetDetection().m_pSpeedingCandidate;
    }
    else
    {
        targetSimable = g_pGame->pPursuit->Pursuit().FocusTarget();
    }

    const auto& raceRules = g_pGame->pRace->Race().GetRules();
    const int requiredArrests = raceRules.RequiredArrestCount();
    const int objectiveArrests = std::min(raceRules.ArrestedCount(), requiredArrests);
    auto* target = g_pGame->pPursuit->pTargeting->FindPursuitTarget(targetSimable);
    if (displayedTarget)
    {
        *displayedTarget = target;
    }
    if (!target)
    {
        if (!policeRaceActive)
        {
            return false;
        }
        const char* state = g_pGame->pRace->Race().GetRules().Outcome() == PoliceRaceOutcome::VictoryPending
                                ? "OBJECTIVE COMPLETE"
                                : g_pGame->pRace->Race().GetRules().Outcome() == PoliceRaceOutcome::FailurePending
                                ? "TARGET ESCAPED"
                                : requiredArrests > 0 && objectiveArrests >= requiredArrests
                                ? "OBJECTIVE COMPLETE"
                                : "ACQUIRING TARGET";
        wsprintfA(text, "POLICE RACE %ld/%ld - %s", objectiveArrests, requiredArrests, state);
        return true;
    }

    const char* vehicleName = g_pGame->pVehicles->GetVehicle(target->vehicle).GetVehicleName();
    if (!vehicleName || !*vehicleName)
    {
        vehicleName = "RACER";
    }

    if (g_pGame->pPlayer->Session().IsJoining())
    {
        const bool switchingTarget = g_pGame->pPursuit->Pursuit().GetTargetSelector().IsInProgress();
        if (policeRaceActive)
        {
            wsprintfA(
                text,
                switchingTarget ? "POLICE %ld/%ld - SWITCH %.18s" : "POLICE %ld/%ld - DISPATCH %.18s",
                objectiveArrests,
                requiredArrests,
                vehicleName
            );
        }
        else
        {
            wsprintfA(text, switchingTarget ? "SWITCHING TARGET %.24s" : "DISPATCHING TARGET %.24s", vehicleName);
        }
        return true;
    }

    if (g_pGame->pPlayer->Session().HasJoinFailed())
    {
        lstrcpynA(text, "PURSUIT UNAVAILABLE", textCapacity);
        return true;
    }

    if (g_pGame->pPlayer->Session().IsActive())
    {
        native::IPursuit* pursuit = g_pGame->pPlayer->Session().activePursuit;
        const int unitCount = g_pGame->pAI->GetPursuit(pursuit).IsValid()
                                  ? g_pGame->pAI->GetPursuit(pursuit).GetNumCops()
                                  : target->nativeCopCount;
        const bool cooldown = g_pGame->pAI->GetPursuit(pursuit).IsValid() && g_pGame->pAI->GetPursuit(pursuit).
                              IsInCooldown();
        const bool inSight = g_pGame->pAI->GetPursuit(pursuit).IsValid()
                                 ? g_pGame->pAI->GetPursuit(pursuit).IsPerpInSight()
                                 : target->inSight;
        const bool canBust = g_pGame->pAI->GetPursuit(pursuit).IsValid() && g_pGame->pAI->GetPursuit(pursuit).
                             PursuitMeterCanShowBusted();
        const bool busted = g_pGame->pAI->GetPursuit(pursuit).IsValid() && (
                                g_pGame->pAI->GetPursuit(pursuit).IsPerpBusted() || g_pGame->pAI->GetPursuit(pursuit).
                                GetPursuitStatus() == PursuitStatus::Busted);
        float arrestProgress = g_pGame->pAI->GetPursuit(pursuit).IsValid()
                                   ? g_pGame->pAI->GetPursuit(pursuit).GetArrestProgress()
                                   : target->arrestProgress;
        if (!std::isfinite(arrestProgress) || arrestProgress < 0.0f)
        {
            arrestProgress = 0.0f;
        }
        else if (arrestProgress > 1.0f)
        {
            arrestProgress = 1.0f;
        }
        const int arrestPercent = static_cast<int>(
            arrestProgress * numeric::PercentScale + numeric::PositiveIntegerRoundingBias);
        if (policeRaceActive)
        {
            if (busted)
            {
                wsprintfA(text, "POLICE %ld/%ld - %.14s BUSTED", objectiveArrests, requiredArrests, vehicleName);
            }
            else if (cooldown)
            {
                wsprintfA(text, "POLICE %ld/%ld - SEARCH %.15s", objectiveArrests, requiredArrests, vehicleName);
            }
            else if (canBust)
            {
                wsprintfA(
                    text,
                    "POLICE %ld/%ld - ARREST %ld%% %.10s",
                    objectiveArrests,
                    requiredArrests,
                    arrestPercent,
                    vehicleName
                );
            }
            else
            {
                wsprintfA(text, "POLICE %ld/%ld - PURSUE %.16s", objectiveArrests, requiredArrests, vehicleName);
            }
            g_pGame->pPursuit->pBackup->AppendBackupCountdownToHudText(text, textCapacity, pursuit);
            return true;
        }
        if (busted)
        {
            wsprintfA(text, "TARGET %.14s - BUSTED U%ld", vehicleName, unitCount);
        }
        else if (canBust)
        {
            wsprintfA(text, "TARGET %.12s - ARREST %ld%% U%ld", vehicleName, arrestPercent, unitCount);
        }
        else if (cooldown)
        {
            wsprintfA(text, "TARGET %.16s - SEARCH U%ld", vehicleName, unitCount);
        }
        else if (unitCount <= 0)
        {
            wsprintfA(text, "TARGET %.18s - NO UNITS", vehicleName);
        }
        else
        {
            wsprintfA(text, "TARGET %.16s - %s U%ld", vehicleName, inSight ? "PURSUED" : "EVADING", unitCount);
        }
        g_pGame->pPursuit->pBackup->AppendBackupCountdownToHudText(text, textCapacity, pursuit);
        return true;
    }

    if (policeRaceActive)
    {
        wsprintfA(text, "POLICE %ld/%ld - TARGET %.24s", objectiveArrests, requiredArrests, vehicleName);
        return true;
    }

    const DWORD now = GetTickCount();
    const bool promptConfirmed = g_pGame->pPursuit->Pursuit().GetDetection().m_pAcceptedOffender || (
                                     g_pGame->pPursuit->Pursuit().GetDetection().m_pSpeedingCandidate == target->simable
                                     && now - g_pGame->pPursuit->Pursuit().GetDetection().m_dwCandidateSince >= g_pGame
                                     ->pPlatform->Configuration().m_dwDetectionConfirmation);
    if (promptConfirmed && g_pGame->pPursuit->pTargeting->IsRacerVisibleToPlayer(target->vehicle))
    {
        if (g_pGame->pPursuit->Pursuit().GetDetection().m_pAcceptedOffender)
        {
            lstrcpynA(text, "PURSUIT REQUEST ACCEPTED", textCapacity);
        }
        else
        {
            // Keep the string stable. Continuously embedding the live speed
            // made the stock message widget restart its transition on almost
            // every frame.
            wsprintfA(text, "SPEEDING %.20s - H: PURSUE", vehicleName);
        }
        return true;
    }

    if ((g_pGame->pPlatform->Configuration().m_bShowTargetInfo || g_pGame->pPlatform->Configuration().
                                                                           m_bDebugTargetOverlay) && g_pGame->pPursuit->
        pTargeting->IsRacerDetected(target->vehicle))
    {
        wsprintfA(text, "TARGET %ld: %.24s", target->raceIndex + 1, vehicleName);
        return true;
    }
    return false;
}

namespace
{
std::string RaceLabel(const char* english, const wchar_t* russian)
{
    if (!g_pGame->pFrontend->pLanguage->IsLanguage(game::frontend_language::Russian))
    {
        return english;
    }
    char encoded[192]{};
    g_pGame->pFrontend->pLanguage->EncodeText(russian, encoded, sizeof(encoded));
    return encoded;
}
}

void CHudSystem::OnRaceResultsRefreshed()
{
    if (m_hasRaceResult && !m_hud.UpdateRaceResults(m_raceResult))
    {
        g_pGame->pPlatform->LogMessage("police race results: native table nodes unavailable");
    }
}

void CHudSystem::OnFrontendPackageReady(const char* name)
{
    if (!name)
    {
        return;
    }
    if (!lstrcmpiA(name, "PostRace_Results.fng"))
    {
        if (m_hasRaceResult)
        {
            m_hud.SuppressStockRaceBoard();
        }
        // Enter also opens standings during a live race, before any result
        // snapshot exists. HUD ticks may stop as soon as this screen opens.
        m_hud.HideCustomTargetPanel();
        // The native screen refresh fills the table after package startup.
    }
    else if (!lstrcmpiA(name, "HUD_SingleRace.fng") || !lstrcmpiA(name, "MainMenu.fng") || !lstrcmpiA(
                 name,
                 "MainMenu_Sub.fng"
             ))
    {
        m_hud.HideRacePanel();
        m_hasRaceResult = false;
        m_panelEvent = nullptr;
    }
}

void CHudSystem::OnPoliceArrestRecorded(const PoliceArrestEvent& event)
{
    m_hud.QueueArrestExperience(event.displayName, event.awardedExperience);
}

void CHudSystem::OnPolicePlayerBindingStarted()
{
    m_hud.GetState().m_szStatusText[0] = '\0';
    m_hud.GetState().m_dwNextTelemetry = 0;
    m_hud.GetState().m_pLastDebugTarget = nullptr;
    SetPolicePlayerMinimapClassification(true);
}

void CHudSystem::OnPolicePlayerDetached()
{
    SetPolicePlayerMinimapClassification(false);
    m_hud.GetState().m_szStatusText[0] = '\0';
}

void CHudSystem::OnRaceIntervalStarted()
{
    m_hasRaceResult = false;
    m_raceResult = {};
    m_racePanelElapsed = 0;
    m_racePanelTick = 0;
    m_panelEvent = g_pGame->pRace->GetStatus().GetParameters();
    std::memset(m_raceNames, 0, sizeof(m_raceNames));
    m_raceStartingExperience = g_pGame->pCareer->PoliceCareerProfile().State().nExperience;
}

void CHudSystem::OnPoliceRaceResult(const PoliceRaceResultEvent& event)
{
    m_raceResult = {};
    std::snprintf(
        m_raceResult.title,
        sizeof(m_raceResult.title),
        "%s",
        RaceLabel("INTERCEPTION", L"ИТОГИ ПЕРЕХВАТА").c_str()
    );
    std::snprintf(
        m_raceResult.count,
        sizeof(m_raceResult.count),
        "%s",
        event.victory
            ? RaceLabel("OPERATION SUCCESS", L"ОПЕРАЦИЯ УСПЕШНА").c_str()
            : RaceLabel("OPERATION FAILED", L"ОПЕРАЦИЯ ПРОВАЛЕНА").c_str()
    );
    std::snprintf(
        m_raceResult.rows[0],
        sizeof(m_raceResult.rows[0]),
        "%s: %d/%d",
        RaceLabel("ARRESTED", L"ЗАДЕРЖАНО").c_str(),
        event.arrested,
        event.opponents
    );
    std::snprintf(
        m_raceResult.rows[1],
        sizeof(m_raceResult.rows[1]),
        "%s: %d",
        RaceLabel("ESCAPED", L"УШЛО").c_str(),
        event.escaped
    );
    const auto experience = event.totalExperience;
    std::snprintf(
        m_raceResult.rows[2],
        sizeof(m_raceResult.rows[2]),
        "%s: %02lu:%02lu",
        RaceLabel("TIME", L"ВРЕМЯ").c_str(),
        static_cast<unsigned long>(m_racePanelElapsed / 60000u),
        static_cast<unsigned long>((m_racePanelElapsed / 1000u) % 60u)
    );
    std::snprintf(
        m_raceResult.rows[3],
        sizeof(m_raceResult.rows[3]),
        "%s: %lu XP",
        RaceLabel("EXPERIENCE", L"ПОЛУЧЕНО ОПЫТА").c_str(),
        static_cast<unsigned long>(experience >= m_raceStartingExperience ? experience - m_raceStartingExperience : 0u)
    );
    m_hasRaceResult = true;
    // PhotoFinish can stop HUD ticks immediately. Do not leave native race
    // widgets visible during the transition to the results frontend.
    m_hud.SuppressStockRaceBoard();
    m_hud.HideRacePanel();
}

bool CHudSystem::UpdateRacePanel()
{
    const auto race = g_pGame->pRace->GetStatus();
    const auto& rules = g_pGame->pRace->Race().GetRules();
    if (m_panelEvent != race.GetParameters())
    {
        m_panelEvent = race.GetParameters();
        std::memset(m_raceNames, 0, sizeof(m_raceNames));
        m_hasRaceResult = false;
        m_racePanelElapsed = 0;
        m_raceStartingExperience = g_pGame->pCareer->PoliceCareerProfile().State().nExperience;
    }
    // The objective controller starts with driving; the frontend roster is
    // already available during the countdown. Do not start gameplay early.
    const bool objectiveRunning = rules.IsRunning();
    int opponentCount = rules.OpponentCount();
    int requiredArrests = rules.RequiredArrestCount();
    const int arrestedCount = objectiveRunning ? rules.ArrestedCount() : 0;
    if (!objectiveRunning)
    {
        opponentCount = 0;
        const auto player = g_pGame->pPlayer->GetSimable().GetNativeObject();
        for (int i = 0; i < race.GetRacerCount(); ++i)
        {
            const auto racer = race.GetRacer(i);
            if (racer.IsValid() && racer.GetSimable() != player)
            {
                ++opponentCount;
            }
        }
        requiredArrests = g_pGame->pRace->CurrentObjective().RequiredArrestCount(opponentCount);
    }
    PoliceRacePanel model{};
    const auto title = RaceLabel("INTERCEPTION", L"ПЕРЕХВАТ");
    std::snprintf(
        model.title,
        sizeof(model.title),
        "%s %02lu:%02lu",
        title.c_str(),
        static_cast<unsigned long>(m_racePanelElapsed / 60000u),
        static_cast<unsigned long>((m_racePanelElapsed / 1000u) % 60u)
    );
    const auto count = RaceLabel("ARRESTED", L"ЗАДЕРЖАНО");
    std::snprintf(
        model.count,
        sizeof(model.count),
        "%s %d/%d | %s: %d",
        count.c_str(),
        arrestedCount,
        opponentCount,
        RaceLabel("GOAL", L"ЦЕЛЬ").c_str(),
        requiredArrests
    );
    const auto player = g_pGame->pPlayer->GetSimable().GetNativeObject();
    const auto selected = g_pGame->pPlayer->Session().activeTarget
                              ? g_pGame->pPlayer->Session().activeTarget
                              : g_pGame->pPursuit->Pursuit().FocusTarget();
    int row = 0;
    // Larger custom rosters paginate rather than drawing over the speedometer.
    const int pages = std::max(1, (opponentCount + 7) / 8);
    const int page = static_cast<int>((GetTickCount() / 5000u) % static_cast<DWORD>(pages));
    if (pages > 1)
    {
        std::snprintf(model.title, sizeof(model.title), "%s %d/%d", title.c_str(), page + 1, pages);
    }
    int opponent = 0;
    for (int index = 0; index < race.GetRacerCount() && index < 16; ++index)
    {
        const auto info = race.GetRacer(index);
        auto* simable = info.GetSimable();
        if (!info.IsValid() || simable == player)
        {
            continue;
        }
        auto* target = g_pGame->pPursuit->pTargeting->FindPursuitTarget(simable);
        if (target && g_pGame->pPursuit->pTargeting->IsCurrentWorldTarget(*target))
        {
            const auto* name = g_pGame->pVehicles->GetVehicle(target->vehicle).GetDisplayName();
            if (name && *name)
            {
                std::snprintf(m_raceNames[index], sizeof(m_raceNames[index]), "%s", name);
            }
        }
        if (!m_raceNames[index][0])
        {
            std::snprintf(
                m_raceNames[index],
                sizeof(m_raceNames[index]),
                "%s %d",
                RaceLabel("RACER", L"ГОНЩИК").c_str(),
                opponent + 1
            );
        }
        if (opponent++ / 8 != page)
        {
            continue;
        }
        std::string state;
        if (info.IsBusted() || g_pGame->pRace->Race().IsArrestedOpponent(race.GetParameters(), simable))
        {
            state = RaceLabel("ARRESTED", L"ЗАДЕРЖАН");
        }
        else if (info.IsFinished() || g_pGame->pRace->Race().IsFinishedOpponent(race.GetParameters(), simable))
        {
            state = RaceLabel("ESCAPED", L"УШЁЛ");
        }
        else if (info.IsDisabled() || info.DidNotFinish())
        {
            state = RaceLabel("OUT", L"ВЫБЫЛ");
        }
        else if (target && g_pGame->pPursuit->pTargeting->IsCurrentWorldTarget(*target) && g_pGame->pPursuit->pTargeting
                 ->IsRacerVisibleToPlayer(target->vehicle) && std::isfinite(target->distanceToPlayerSquared) && target->
                 distanceToPlayerSquared >= 0.0f)
        {
            char distance[48]{};
            std::snprintf(
                distance,
                sizeof(distance),
                "%.0f %s",
                std::sqrt(target->distanceToPlayerSquared),
                RaceLabel("m", L"м").c_str()
            );
            state = distance;
        }
        else
        {
            state = RaceLabel("SEARCH", L"ПОИСК");
        }
        if (simable && simable == selected)
        {
            model.selectedRow = row;
        }
        std::snprintf(
            model.rows[row++],
            sizeof(model.rows[0]),
            "%s %s - %s",
            simable && simable == selected ? ">" : "",
            m_raceNames[index],
            state.c_str()
        );
    }
    if (g_pGame->pPursuit->PlayerPursuitPresentationActive())
    {
        const auto pursuit = g_pGame->pAI->GetPursuit(g_pGame->pPlayer->Session().activePursuit);
        const float progress = pursuit.GetArrestProgress();
        if (pursuit.GetPursuitStatus() == PursuitStatus::Cooldown)
        {
            std::snprintf(model.action, sizeof(model.action), "%s", RaceLabel("SEARCH", L"ПОИСК").c_str());
        }
        else if (std::isfinite(progress))
        {
            model.arrestProgress = std::clamp(progress, 0.0f, 1.0f);
            std::snprintf(
                model.action,
                sizeof(model.action),
                "%s %d%%",
                RaceLabel("ARREST", L"АРЕСТ").c_str(),
                static_cast<int>(model.arrestProgress * 100.0f)
            );
        }
    }
    else if (race.IsRaceTimerRunning() && selected && g_pGame->pPursuit->pTargeting->FindPursuitTarget(selected) && !
             g_pGame->pPlayer->Session().IsJoining())
    {
        const auto* target = g_pGame->pPursuit->pTargeting->FindPursuitTarget(selected);
        if (g_pGame->pPursuit->pTargeting->IsCurrentWorldTarget(*target) && g_pGame->pPursuit->pTargeting->
            IsSelectablePursuitTarget(*target, true) && g_pGame->pPursuit->pTargeting->IsRacerVisibleToPlayer(
                target->vehicle
            ))
        {
            char key[32]{};
            const auto vk = g_pGame->pPlatform->Configuration().m_nPursuitKey;
            const UINT scan = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
            if (!GetKeyNameTextA(static_cast<LONG>(scan << kKeyNameScanCodeShift), key, sizeof(key)))
            {
                std::snprintf(key, sizeof(key), "VK %02X", vk);
            }
            std::snprintf(
                model.action,
                sizeof(model.action),
                "[%s] %s",
                key,
                RaceLabel("START PURSUIT", L"НАЧАТЬ ПОГОНЮ").c_str()
            );
        }
    }
    if (!model.action[0])
    {
        std::snprintf(
            model.action,
            sizeof(model.action),
            "%s: %d",
            RaceLabel("ARRESTS REQUIRED", L"НУЖНО АРЕСТОВ").c_str(),
            requiredArrests
        );
    }
    if (requiredArrests > 0 && arrestedCount >= requiredArrests)
    {
        std::snprintf(
            model.count,
            sizeof(model.count),
            "%s %d/%d - %s",
            count.c_str(),
            arrestedCount,
            opponentCount,
            RaceLabel("SUCCESS", L"УСПЕХ").c_str()
        );
    }
    const auto nextKey = g_pGame->pPlatform->Configuration().m_nNextTargetKey;
    if (nextKey > 0)
    {
        char key[32]{};
        // Keep letter bindings recognizable regardless of keyboard layout.
        if (nextKey >= 'A' && nextKey <= 'Z')
        {
            std::snprintf(key, sizeof(key), "%c", nextKey);
        }
        else if (!GetKeyNameTextA(
            static_cast<LONG>(MapVirtualKeyA(nextKey, MAPVK_VK_TO_VSC) << kKeyNameScanCodeShift),
            key,
            sizeof(key)
        ))
        {
            std::snprintf(key, sizeof(key), "VK %02X", nextKey);
        }
        std::snprintf(
            model.hint,
            sizeof(model.hint),
            "[%s] %s",
            key,
            RaceLabel("SWITCH TARGET", L"СМЕНИТЬ ЦЕЛЬ").c_str()
        );
    }
    model.rowCount = row;
    return m_hud.UpdateRacePanel(model);
}

void CHudSystem::UpdatePoliceHudPanel(CHudWidgetArray& hud)
{
    m_hud.HidePursuitRequest();
    const auto& detection = g_pGame->pPursuit->Pursuit().GetDetection();
    const bool raceRequest = g_pGame->pRace->PoliceArrestRaceActive();
    if (raceRequest && g_pGame->pRace->Race().GetRules().IsRunning())
    {
        m_hud.HideTargetPanel(hud);
        UpdateRacePanel();
        return;
    }
    m_hud.HideRacePanel();
    const bool candidateReady = raceRequest
                                    ? g_pGame->pPursuit->Pursuit().FocusTarget() != nullptr
                                    : detection.m_pSpeedingCandidate && GetTickCount() - detection.m_dwCandidateSince >=
                                      g_pGame->pPlatform->Configuration().m_dwDetectionConfirmation;
    if (!g_pGame->pAI->GetPursuit(g_pGame->pPursuit->Pursuit().NativePursuit()).IsValid() && !g_pGame->pPlayer->
        Session().IsActive() && !g_pGame->pPlayer->Session().IsJoining() && !g_pGame->pPlayer->Session().HasJoinFailed()
        && !detection.m_pAcceptedOffender && candidateReady)
    {
        auto* candidate = g_pGame->pPursuit->pTargeting->FindPursuitTarget(
            raceRequest ? g_pGame->pPursuit->Pursuit().FocusTarget() : detection.m_pSpeedingCandidate
        );
        if (candidate && !candidate->arrestedInFreeRoam && (raceRequest
                                                                ? g_pGame->pPursuit->pTargeting->
                                                                           IsSelectablePursuitTarget(*candidate, true)
                                                                : candidate->worldGeneration == detection.
                                                                  m_nCandidateWorldGeneration) && g_pGame->pPursuit->
            pTargeting->IsCurrentWorldTarget(*candidate) && g_pGame->pPursuit->pTargeting->IsRacerVisibleToPlayer(
                candidate->vehicle
            ))
        {
            if (!raceRequest)
            {
                m_hud.HideTargetPanel(hud);
            }
            static constexpr std::size_t kNameCapacity = 192;
            char name[kNameCapacity]{};
            g_pGame->pPursuit->FormatPoliceTargetLabel(*candidate, name, sizeof(name));
            static constexpr std::size_t kKeyCapacity = 32;
            char key[kKeyCapacity]{};
            const UINT scan = MapVirtualKeyA(g_pGame->pPlatform->Configuration().m_nPursuitKey, MAPVK_VK_TO_VSC);
            if (!GetKeyNameTextA(static_cast<LONG>(scan << kKeyNameScanCodeShift), key, sizeof(key)))
            {
                wsprintfA(key, "VK %02X", g_pGame->pPlatform->Configuration().m_nPursuitKey);
            }
            static constexpr std::size_t kActionCapacity = 64;
            char action[kActionCapacity]{};
            wsprintfA(action, "[%s] START PURSUIT", key);
            m_hud.UpdatePursuitRequest(name, action);
            return;
        }
    }
    if (raceRequest)
    {
        if (!g_pGame->pRace->Race().GetRules().IsRunning())
        {
            m_hud.HideTargetPanel(hud);
        }
        return;
    }
    // Outside a race this overlay describes only the committed pursuit assignment.
    // Patrol detections and join candidates must never make it visible.
    if (!g_pGame->pPursuit->PlayerPursuitPresentationActive())
    {
        m_hud.HideTargetPanel(hud);
        return;
    }
    auto* target = g_pGame->pPursuit->pTargeting->FindPursuitTarget(g_pGame->pPlayer->Session().activeTarget);
    if (!target || !target->vehicle || !g_pGame->pVehicles->GetVehicle(target->vehicle).IsActive() || g_pGame->pVehicles
        ->GetVehicle(target->vehicle).IsDestroyed())
    {
        m_hud.HideTargetPanel(hud);
        return;
    }
    const char* name = g_pGame->pVehicles->GetVehicle(target->vehicle).GetDisplayName();
    if (!name || !*name)
    {
        m_hud.HideTargetPanel(hud);
        return;
    }
    LogFocusedTarget(target);
    SPoliceHUDPanelModel model{};
    model.m_bAssignedPursuitTarget = true;
    g_pGame->pPursuit->FormatPoliceTargetLabel(*target, model.m_szTarget, sizeof(model.m_szTarget));
    m_hud.UpdateTargetPanel(hud, model);
}

void CHudSystem::UpdateNativePolicePursuitBoardModel(CHudWidgetArray& hud)
{
    if (!g_pGame->pPursuit->PolicePlayerMode(nullptr, nullptr))
    {
        return;
    }
    const auto board = hud.GetPursuitBoard();
    native::IPursuit* pursuit = g_pGame->pPlayer->Session().activePursuit;
    const bool active = g_pGame->pPursuit->PolicePlayerMode(nullptr, nullptr) && g_pGame->pPursuit->
                        PlayerPursuitPresentationActive();
    int unitCount = active ? g_pGame->pAI->GetPursuit(pursuit).GetNumCops() : 0;
    if (active && unitCount < 1)
    {
        unitCount = 1;
    }

    float arrestProgress = active ? g_pGame->pAI->GetPursuit(pursuit).GetArrestProgress() : 0.0f;
    const bool busted = active && (g_pGame->pAI->GetPursuit(pursuit).IsPerpBusted() || g_pGame->pAI->GetPursuit(pursuit)
                                   .GetPursuitStatus() == PursuitStatus::Busted);
    const auto nativePursuit = g_pGame->pAI->GetPursuit(active ? pursuit : nullptr);
    // Use the same source for the native board, text overlay and diagnostics.
    const float backupSeconds = active ? g_pGame->pPursuit->pBackup->BackupCountdownSeconds(pursuit) : 0.0f;

    // Override the stock model after its dispatcher. Board slot 5 is the
    // native BACKUP setter (0x568CC0); slot 7 is elapsed pursuit time.
    if (!board.SetModel(active, arrestProgress, busted, backupSeconds, unitCount))
    {
        return;
    }

    const bool validPursuit = nativePursuit.IsValid() && g_pGame->pPlatform->pMemory->IsReadable(
                                  pursuit,
                                  game::layout::PursuitRecentCopDestroyedType + sizeof(std::uint32_t)
                              );
    board.SetTakedownCount(
        nativePursuit.GetNumCopsDestroyed(),
        validPursuit ? game::Field<std::uint32_t>(pursuit, game::layout::PursuitRecentCopDestroyedType) : 0u,
        validPursuit ? game::Field<int>(pursuit, game::layout::PursuitCopDestroyedBonusMultiplier) : 0,
        validPursuit ? game::Field<int>(pursuit, game::layout::PursuitRecentCopDestroyedRepPoints) : 0
    );
    board.SetTargetInSight(active && nativePursuit.IsPerpInSight());
    board.SetElapsedSeconds(active ? nativePursuit.GetPursuitDuration() : 0.0f);
    board.SetGaugeCurrent(active ? nativePursuit.GetCoolDownTimeRemaining() : 0.0f);
    const float cooldownRequired = active ? nativePursuit.GetCoolDownTimeRequired() : 1.0f;
    board.SetGaugeMaximum(std::isfinite(cooldownRequired) && cooldownRequired > 0.0f ? cooldownRequired : 1.0f);

    const float heat = active
                           ? g_pGame->pAI->FindPerpetrator(
                               g_pGame->pVehicles->GetSimable(nativePursuit.GetTargetSimable()).GetVehicle()
                           ).GetHeat()
                           : 0.0f;
    hud.SetPursuitHeat(std::isfinite(heat) && heat >= 1.0f ? heat : 0.0f);

    // Pursuit Bounty shows the XP for arresting the focused suspect.
    // Only the first confirmed player arrest commits this reward.
    const bool showExperience = active && g_pGame->pFrontend->PoliceCareerMenu().HasActivePoliceCareer();
    const auto arrestExperience = showExperience ? g_pGame->pCareer->pProgression->ArrestExperience(heat) : 0u;
    board.SetBounty(arrestExperience);
    if (showExperience)
    {
        static constexpr std::size_t kRewardTextCapacity = 32;
        char rewardText[kRewardTextCapacity]{};
        wsprintfA(rewardText, "%lu XP", static_cast<unsigned long>(arrestExperience));
        // Native pursuit-board bounty text (+0x9C), resolved anew each frame.
        g_pGame->pFrontend->GetPackage("HUD_SingleRace.fng").SetLiteralTextNode(
            game::hud::PursuitBountyText,
            rewardText
        );
    }

    board.SetMilestones(hud.IsPresentationEnabled() ? career::MilestoneHud() : nfs::PursuitMilestoneDisplay{});

    if (active && !m_hud.GetState().m_bPursuitBoardLogged)
    {
        g_pGame->pPlatform->LogMessage("native pursuit board bound to focused AI-racer pursuit");
        m_hud.GetState().m_bPursuitBoardLogged = true;
    }
    else if (!active)
    {
        m_hud.GetState().m_bPursuitBoardLogged = false;
    }
}

void CHudSystem::ApplyPursuitHud(CHudWidgetArray& hud)
{
    const auto raceStatus = g_pGame->pRace->GetStatus();
    // Native objectives retain stock race widgets, including the countdown.
    if (g_pGame->pRace->UsesStandardRacerRules())
    {
        m_hud.HideCustomTargetPanel();
        if (raceStatus.GetPlayMode() == nfs::eRPM_Racing && !g_pGame->pSound->IsGameAudioPaused() && !Hud().
            IsServiceScreenActive() && !g_pGame->pFrontend->GetPackage("PostRace_Results.fng").IsLoaded())
        {
            m_hud.RestoreStockRaceBoard();
        }
        return;
    }
    const bool policeRaceHud = g_pGame->pPlatform->Configuration().m_bEnabled && g_pGame->pPlayer->HasPoliceRole() &&
                               raceStatus.GetPlayMode() == nfs::eRPM_Racing && !g_pGame->pRace->
                               UsesStandardRacerRules();
    const bool resultsOpen = g_pGame->pFrontend->GetPackage("PostRace_Results.fng").IsLoaded();
    if (policeRaceHud || m_hasRaceResult)
    {
        m_hud.SuppressStockRaceBoard();
    }
    // Leaving Racing is not permission to show its widgets: PhotoFinish and
    // free roam still retain the package. Restore only for a playable racer race.
    else if (raceStatus.GetPlayMode() == nfs::eRPM_Racing && !resultsOpen && !g_pGame->pRace->State().
             m_bPostRaceResultsPending && !g_pGame->pSound->IsGameAudioPaused() && !Hud().IsServiceScreenActive())
    {
        m_hud.RestoreStockRaceBoard();
    }
    if (resultsOpen)
    {
        m_hud.HideCustomTargetPanel();
        return;
    }
    // Presentation is ready before IsActivelyRacing and police pursuit mode.
    if (policeRaceHud && !m_hasRaceResult && g_pGame->pWorld->IsAvailable() && !g_pGame->pWorld->IsLoading() && !g_pGame
        ->pSound->IsGameAudioPaused() && !Hud().IsServiceScreenActive())
    {
        m_hud.HideTargetPanel(hud);
        UpdateRacePanel();
        return;
    }
    if (!g_pGame->pPursuit->PolicePlayerMode(nullptr, nullptr) || !g_pGame->pWorld->IsAvailable() || g_pGame->pSound->
        IsGameAudioPaused() || Hud().IsServiceScreenActive())
    {
        m_hud.HideTargetPanel(hud);
        return;
    }
    m_hud.HidePlayerPursuitMeters(hud);
    UpdatePoliceHudPanel(hud);
}

bool CHudSystem::ActivatePoliceHudPackage(void* manager, std::uint32_t category)
{
    if (!manager)
    {
        return false;
    }
    auto policeHud = g_pGame->pFrontend->GetPackage("CopPlayerHUD.fng");
    if (policeHud.IsLoaded())
    {
        return true;
    }

    return policeHud.Load(manager, category) != nullptr;
}

void CHudSystem::TryActivatePendingPoliceHud()
{
    if (!m_pendingPoliceHudManager || !g_pGame->pResources->IsPoliceHudReady())
    {
        return;
    }
    if (!ActivatePoliceHudPackage(m_pendingPoliceHudManager, m_pendingPoliceHudCategory))
    {
        return;
    }
    m_pendingPoliceHudManager = nullptr;
    m_policeHudDeferredLogged = false;
    g_pGame->pPlatform->LogMessage("deferred CopPlayerHUD.fng activation completed on HUD tick");
}
} // namespace cpa::runtime
