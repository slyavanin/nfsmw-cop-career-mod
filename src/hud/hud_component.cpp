#include "hud/hud_component.hpp"

#include "audio/audio_component.hpp"
#include "backup/backup_component.hpp"
#include "career/career_component.hpp"
#include "career/police_garage.hpp"
#include "core/code_patch.hpp"
#include "core/constants/numeric_constants.hpp"
#include "core/constants/platform_constants.hpp"
#include "core/game_memory.hpp"
#include "core/logger.hpp"
#include "hooks/game_hooks.hpp"
#include "hooks/police_hook_state.hpp"
#include "hud/constants/hud_constants.hpp"
#include "nfs/hud_minimap.hpp"
#include "nfs/hud_widgets.hpp"
#include "nfs/mw05/constants.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/perpetrator.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/pursuit_component.hpp"
#include "pursuit/targeting_component.hpp"
#include "pursuit/types/pursuit_target.hpp"
#include "race/race_component.hpp"
#include "runtime/types/police_configuration.hpp"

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

HudComponent::HudComponent(
    void (*log)(const char*),
    SPoliceConfiguration& config,
    const SPoliceHookState& hooks,
    AudioComponent& audio,
    BackupComponent& backup,
    CareerComponent& career,
    PursuitComponent& pursuit,
    RaceComponent& race,
    TargetingComponent& targeting
) :
    m_log(log),
    m_config(config),
    m_hooks(hooks),
    m_audioComponent(audio),
    m_backupComponent(backup),
    m_careerComponent(career),
    m_pursuitComponent(pursuit),
    m_raceComponent(race),
    m_targetingComponent(targeting)
{
}

void HudComponent::SetPolicePlayerMinimapClassification(bool enabled)
{
    if (!m_hud.SetPoliceMinimapEnabled(enabled))
    {
        return;
    }
    m_log(enabled ? "local player minimap marker styled as police" : "normal player minimap marker restored");
}

void HudComponent::OnHudTick(void* self, std::uint32_t argument1, std::uint32_t argument2)
{
    CHudWidgetArray hud(self);
    TryActivatePendingPoliceHud();
    InstallAbilityKeyPatches();
    m_pursuitComponent.UpdateController();
    m_audioComponent.UpdatePoliceSirenBackingState();
    m_audioComponent.UpdatePlayerSirenMixer();
    UpdateNativePolicePursuitBoardModel(hud);
    m_hooks.m_pHudTick(self, argument1, argument2);
    career::CPoliceGarage::DeliverPromotionMail();
    // The stock HUD dispatcher looks up the local player's pursuit. Bind
    // the board back to the focused AI racer's pursuit after that pass too;
    // the corrected model is then consumed at the start of the next frame.
    UpdateNativePolicePursuitBoardModel(hud);
    // The stock tick may begin a world transition (or switch an active race
    // to STANDINGS) and then stop ticking this widget. Perform the complete
    // inactive transition now; waiting for a next frame can leave the old
    // AIPursuit referenced by PlayerCar and SoundAI indefinitely.
    if (!m_pursuitComponent.PolicePlayerMode(nullptr, nullptr) || !m_pursuitComponent.
        PolicePlayerDrivingSessionActive())
    {
        InterlockedExchange(&m_pursuitComponent.State().m_bPoliceRuntimeActive, 0L);
        m_pursuitComponent.UpdateController();
    }
    // A completed race can switch to STANDINGS inside the stock tick. There
    // may be no next HUD tick, so apply the new inactive state immediately.
    m_audioComponent.UpdatePlayerSirenMixer();
    // Apply after the stock tick so a local-player pursuit writer cannot
    // restore BUSTED/EVADE values during this HUD pass.
    ApplyPursuitHud(hud);
    if (m_careerComponent.PoliceCareerMenu().HasActivePoliceCareer() && (
            m_pursuitComponent.PolicePlayerDrivingSessionActive() || m_raceComponent.State().m_bPostRaceResultsPending))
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
    m_raceComponent.ShowPendingPostRaceResults(hud);
}

void* HudComponent::OnHudPackageLoad(void* manager, const char* packageName, std::uint32_t category)
{
    using hooks::FEngLoadPackageFn;
    const auto loadPackage = reinterpret_cast<FEngLoadPackageFn>(GameMemory::Rebase(
        game::address::function::FEngLoadPackage
    ));
    const bool singleRaceHud = packageName && lstrcmpiA(packageName, "HUD_SingleRace.fng") == 0;
    if (singleRaceHud)
    {
        m_log("loading stock HUD_SingleRace.fng at native constructor callsite");
    }
    void* const stockPackage = loadPackage(manager, packageName, category);
    if (!singleRaceHud)
    {
        return stockPackage;
    }
    if (!stockPackage)
    {
        m_log("stock HUD_SingleRace.fng load returned null; " "custom panel skipped");
        return nullptr;
    }
    m_log("stock HUD_SingleRace.fng loaded; loading custom overlay");

    nfs::CFEngPackage policeHud("CopPlayerHUD.fng");
    if (policeHud.IsLoaded())
    {
        m_log("CopPlayerHUD.fng already active beside HUD_SingleRace");
        return stockPackage;
    }

    if (m_careerComponent.LzcResourceLoaderInstalled() && !m_careerComponent.LzcResourceLoader().IsPoliceHudReady())
    {
        m_careerComponent.LzcResourceLoader().EnsurePoliceHudQueued();
        if (!m_careerComponent.LzcResourceLoader().IsPoliceHudReady())
        {
            m_pendingPoliceHudManager = manager;
            m_pendingPoliceHudCategory = game::hud::ResourceCategory;
            if (!m_policeHudDeferredLogged)
            {
                m_log("CopPlayerHUD.fng activation deferred until " "standalone LZC completes");
                m_policeHudDeferredLogged = true;
            }
            return stockPackage;
        }
    }

    const bool policePackage = ActivatePoliceHudPackage(manager, game::hud::ResourceCategory);
    m_log(
        policePackage
            ? "CopPlayerHUD.fng loaded beside HUD_SingleRace.fng"
            : "failed to load CopPlayerHUD.fng beside HUD_SingleRace.fng"
    );
    return stockPackage;
}

bool HudComponent::AnyPoliceHasDirectViewOf(void* vehicle)
{
    const IVehicleView racer(vehicle);
    const IVehicleView player(m_pursuitComponent.Player().GetVehicle());
    if (player.IsValid() && player.IsActive() && !player.IsDestroyed() && player.HasDirectViewOf(racer))
    {
        return true;
    }

    int count = 0;
    auto** components = m_targetingComponent.ActiveVehicleComponents(&count);
    if (!components)
    {
        return false;
    }
    for (int i = 0; i < count; ++i)
    {
        const auto* component = components[i];
        if (!GameMemory::IsReadable(component, game::ActiveVehicleAudioComponent::MinimumReadableSize))
        {
            continue;
        }
        auto* body = component->Vehicle();
        if (!GameMemory::IsReadable(body, game::PhysicsVehicle::MinimumReadableSize))
        {
            continue;
        }
        const auto cop = ISimableView(body->Simable()).GetVehicle();
        if (!cop.IsValid() || cop.GetNativeObject() == vehicle || cop.GetNativeObject() == player.GetNativeObject() || !
            cop.IsPoliceVehicle() || !cop.IsActive() || cop.IsDestroyed())
        {
            continue;
        }
        if (cop.HasDirectViewOf(racer))
        {
            return true;
        }
    }
    return false;
}

void HudComponent::OnMinimapTick(void* self, void* player)
{
    m_hudState.m_bInsideMinimapTick = true;
    m_hooks.m_pMinimapTick(self, player);

    // Keep the native local-player route intact. HudMinimap owns dedicated
    // PLAYERCARINDICATOR objects at +0x90/+0x94; they are not part of the
    // generic AI-cop marker array. Recolor those objects after the stock
    // tick instead of trying to route PlayerCar through an AI marker slot.
    CHudMinimap minimap(self);
    ApplyPolicePlayerMinimapStyle(minimap);
    m_hudState.m_bInsideMinimapTick = false;
}

void HudComponent::ApplyPolicePlayerMinimapStyle(CHudMinimap& minimap)
{
    const bool styledMarker = m_hud.ApplyPoliceMinimapStyle(
        minimap,
        m_audioComponent.PolicePlayerEmergencyEquipmentActive()
    );
    if (styledMarker && !m_hud.GetState().m_bMinimapStyleLogged)
    {
        m_log("dedicated local-player minimap marker recolored as police");
        m_hud.GetState().m_bMinimapStyleLogged = true;
    }
}

void HudComponent::LogFocusedTarget(const PursuitTargetContext* target)
{
    if (!target)
    {
        m_hud.GetState().m_pLastDebugTarget = nullptr;
        return;
    }
    const char* vehicleName = IVehicleView(target->vehicle).GetVehicleName();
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
            GameMemory::IsReadable(target->pursuit) ? *reinterpret_cast<void**>(target->pursuit) : nullptr,
            nfs::AITargetView(IPursuitView(target->pursuit).GetTarget().GetNativeObject()).GetSimable(),
            target->assignedCops,
            target->nativeCopCount,
            static_cast<int>(target->cooldownSecondsRemaining + numeric::PositiveIntegerRoundingBias),
            target->inSight ? 1 : 0
        );
        m_log(line);
        m_hud.GetState().m_pLastDebugTarget = target->simable;
    }
}

bool HudComponent::BuildPoliceHudPanelText(char* text, int textCapacity, PursuitTargetContext** displayedTarget)
{
    if (!text || textCapacity <= 0)
    {
        return false;
    }
    text[0] = '\0';
    const bool policeRaceActive = m_raceComponent.Race().GetRules().IsActive();
    if (m_pursuitComponent.Pursuit().GetSession().IsActive() && !m_pursuitComponent.PlayerPursuitPresentationActive() &&
        !policeRaceActive)
    {
        if (displayedTarget)
        {
            *displayedTarget = nullptr;
        }
        return false;
    }

    void* targetSimable = nullptr;
    if (m_pursuitComponent.Pursuit().GetSession().IsActive())
    {
        targetSimable = m_pursuitComponent.Pursuit().GetSession().activeTarget;
    }
    else if (m_pursuitComponent.Pursuit().GetSession().IsJoining())
    {
        targetSimable = m_pursuitComponent.Pursuit().GetSession().candidateTarget;
    }
    else if (m_pursuitComponent.Pursuit().GetSession().HasJoinFailed())
    {
        targetSimable = m_pursuitComponent.Pursuit().GetSession().candidateTarget;
    }
    else if (m_pursuitComponent.Pursuit().GetDetection().m_pAcceptedOffender)
    {
        targetSimable = m_pursuitComponent.Pursuit().GetDetection().m_pAcceptedOffender;
    }
    else if (m_pursuitComponent.Pursuit().GetDetection().m_pSpeedingCandidate)
    {
        targetSimable = m_pursuitComponent.Pursuit().GetDetection().m_pSpeedingCandidate;
    }
    else
    {
        targetSimable = m_pursuitComponent.Pursuit().FocusTarget();
    }

    auto* target = m_targetingComponent.FindPursuitTarget(targetSimable);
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
        const char* state = m_raceComponent.Race().GetRules().Outcome() == PoliceRaceOutcome::VictoryPending
                                ? "ALL TARGETS BUSTED"
                                : m_raceComponent.Race().GetRules().Outcome() == PoliceRaceOutcome::FailurePending
                                ? "TARGET ESCAPED"
                                : "ACQUIRING TARGET";
        wsprintfA(
            text,
            "POLICE RACE %ld/%ld - %s",
            m_raceComponent.Race().GetRules().ArrestedCount(),
            m_raceComponent.Race().GetRules().OpponentCount(),
            state
        );
        return true;
    }

    const char* vehicleName = IVehicleView(target->vehicle).GetVehicleName();
    if (!vehicleName || !*vehicleName)
    {
        vehicleName = "RACER";
    }

    if (m_pursuitComponent.Pursuit().GetSession().IsJoining())
    {
        const bool switchingTarget = m_pursuitComponent.Pursuit().GetTargetSelector().IsInProgress();
        if (policeRaceActive)
        {
            wsprintfA(
                text,
                switchingTarget ? "POLICE %ld/%ld - SWITCH %.18s" : "POLICE %ld/%ld - DISPATCH %.18s",
                m_raceComponent.Race().GetRules().ArrestedCount(),
                m_raceComponent.Race().GetRules().OpponentCount(),
                vehicleName
            );
        }
        else
        {
            wsprintfA(text, switchingTarget ? "SWITCHING TARGET %.24s" : "DISPATCHING TARGET %.24s", vehicleName);
        }
        return true;
    }

    if (m_pursuitComponent.Pursuit().GetSession().HasJoinFailed())
    {
        lstrcpynA(text, "PURSUIT UNAVAILABLE", textCapacity);
        return true;
    }

    if (m_pursuitComponent.Pursuit().GetSession().IsActive())
    {
        void* pursuit = m_pursuitComponent.Pursuit().GetSession().activePursuit;
        const int unitCount = IPursuitView(pursuit).IsValid()
                                  ? IPursuitView(pursuit).GetNumCops()
                                  : target->nativeCopCount;
        const bool cooldown = IPursuitView(pursuit).IsValid() && IPursuitView(pursuit).IsInCooldown();
        const bool inSight = IPursuitView(pursuit).IsValid() ? IPursuitView(pursuit).IsPerpInSight() : target->inSight;
        const bool canBust = IPursuitView(pursuit).IsValid() && IPursuitView(pursuit).PursuitMeterCanShowBusted();
        const bool busted = IPursuitView(pursuit).IsValid() && (
                                IPursuitView(pursuit).IsPerpBusted() || IPursuitView(pursuit).GetPursuitStatus() ==
                                PursuitStatus::Busted);
        float arrestProgress = IPursuitView(pursuit).IsValid()
                                   ? IPursuitView(pursuit).GetArrestProgress()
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
                wsprintfA(
                    text,
                    "POLICE %ld/%ld - %.14s BUSTED",
                    m_raceComponent.Race().GetRules().ArrestedCount(),
                    m_raceComponent.Race().GetRules().OpponentCount(),
                    vehicleName
                );
            }
            else if (cooldown)
            {
                wsprintfA(
                    text,
                    "POLICE %ld/%ld - SEARCH %.15s",
                    m_raceComponent.Race().GetRules().ArrestedCount(),
                    m_raceComponent.Race().GetRules().OpponentCount(),
                    vehicleName
                );
            }
            else if (canBust)
            {
                wsprintfA(
                    text,
                    "POLICE %ld/%ld - ARREST %ld%% %.10s",
                    m_raceComponent.Race().GetRules().ArrestedCount(),
                    m_raceComponent.Race().GetRules().OpponentCount(),
                    arrestPercent,
                    vehicleName
                );
            }
            else
            {
                wsprintfA(
                    text,
                    "POLICE %ld/%ld - PURSUE %.16s",
                    m_raceComponent.Race().GetRules().ArrestedCount(),
                    m_raceComponent.Race().GetRules().OpponentCount(),
                    vehicleName
                );
            }
            m_backupComponent.AppendBackupCountdownToHudText(text, textCapacity, pursuit, GetTickCount());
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
        m_backupComponent.AppendBackupCountdownToHudText(text, textCapacity, pursuit, GetTickCount());
        return true;
    }

    const DWORD now = GetTickCount();
    const bool promptConfirmed = m_pursuitComponent.Pursuit().GetDetection().m_pAcceptedOffender || (
                                     m_pursuitComponent.Pursuit().GetDetection().m_pSpeedingCandidate == target->simable
                                     && now - m_pursuitComponent.Pursuit().GetDetection().m_dwCandidateSince >= m_config
                                     .m_dwDetectionConfirmation);
    if (promptConfirmed)
    {
        if (m_pursuitComponent.Pursuit().GetDetection().m_pAcceptedOffender)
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

    if (m_config.m_bShowTargetInfo || m_config.m_bDebugTargetOverlay)
    {
        wsprintfA(text, "TARGET %ld: %.24s", target->raceIndex + 1, vehicleName);
        return true;
    }
    return false;
}

void HudComponent::UpdatePoliceHudPanel(CHudWidgetArray& hud)
{
    m_hud.HidePursuitRequest();
    const auto& detection = m_pursuitComponent.Pursuit().GetDetection();
    const bool raceRequest = m_raceComponent.PoliceArrestRaceActive();
    const bool candidateReady = raceRequest
                                    ? m_pursuitComponent.Pursuit().FocusTarget() != nullptr
                                    : detection.m_pSpeedingCandidate && GetTickCount() - detection.m_dwCandidateSince >=
                                      m_config.m_dwDetectionConfirmation;
    if (!IPursuitView(m_pursuitComponent.Pursuit().NativePursuit()).IsValid() && !m_pursuitComponent.Pursuit().
        GetSession().IsActive() && !m_pursuitComponent.Pursuit().GetSession().IsJoining() && !m_pursuitComponent.
        Pursuit().GetSession().HasJoinFailed() && !detection.m_pAcceptedOffender && candidateReady)
    {
        auto* candidate = m_targetingComponent.FindPursuitTarget(
            raceRequest ? m_pursuitComponent.Pursuit().FocusTarget() : detection.m_pSpeedingCandidate
        );
        if (candidate && !candidate->arrestedInFreeRoam && (raceRequest
                                                                ? m_targetingComponent.IsSelectablePursuitTarget(
                                                                    *candidate,
                                                                    true
                                                                )
                                                                : candidate->worldGeneration == detection.
                                                                  m_nCandidateWorldGeneration) && m_targetingComponent.
            IsCurrentWorldTarget(*candidate))
        {
            m_hud.HideTargetPanel(hud);
            static constexpr std::size_t kNameCapacity = 192;
            char name[kNameCapacity]{};
            m_pursuitComponent.FormatPoliceTargetLabel(*candidate, name, sizeof(name));
            static constexpr std::size_t kKeyCapacity = 32;
            char key[kKeyCapacity]{};
            const UINT scan = MapVirtualKeyA(m_config.m_nPursuitKey, MAPVK_VK_TO_VSC);
            if (!GetKeyNameTextA(static_cast<LONG>(scan << kKeyNameScanCodeShift), key, sizeof(key)))
            {
                wsprintfA(key, "VK %02X", m_config.m_nPursuitKey);
            }
            static constexpr std::size_t kActionCapacity = 64;
            char action[kActionCapacity]{};
            wsprintfA(action, "[%s] START PURSUIT", key);
            m_hud.UpdatePursuitRequest(name, action);
            return;
        }
    }
    // This overlay describes only the committed pursuit assignment.
    // Patrol detections and join candidates must never make it visible.
    if (!m_pursuitComponent.PlayerPursuitPresentationActive())
    {
        m_hud.HideTargetPanel(hud);
        return;
    }
    auto* target = m_targetingComponent.FindPursuitTarget(m_pursuitComponent.Pursuit().GetSession().activeTarget);
    if (!target || !target->vehicle || !IVehicleView(target->vehicle).IsActive() || IVehicleView(target->vehicle).
        IsDestroyed())
    {
        m_hud.HideTargetPanel(hud);
        return;
    }
    const char* name = IVehicleView(target->vehicle).GetDisplayName();
    if (!name || !*name)
    {
        m_hud.HideTargetPanel(hud);
        return;
    }
    LogFocusedTarget(target);
    SPoliceHUDPanelModel model{};
    model.m_bAssignedPursuitTarget = true;
    m_pursuitComponent.FormatPoliceTargetLabel(*target, model.m_szTarget, sizeof(model.m_szTarget));
    m_hud.UpdateTargetPanel(hud, model);
}

void HudComponent::UpdateNativePolicePursuitBoardModel(CHudWidgetArray& hud)
{
    if (!m_pursuitComponent.PolicePlayerMode(nullptr, nullptr))
    {
        return;
    }
    const auto board = hud.GetPursuitBoard();
    void* pursuit = m_pursuitComponent.Pursuit().GetSession().activePursuit;
    const bool active = m_pursuitComponent.PolicePlayerMode(nullptr, nullptr) && m_pursuitComponent.
                        PlayerPursuitPresentationActive();
    int unitCount = active ? IPursuitView(pursuit).GetNumCops() : 0;
    if (active && unitCount < 1)
    {
        unitCount = 1;
    }

    float arrestProgress = active ? IPursuitView(pursuit).GetArrestProgress() : 0.0f;
    const bool busted = active && (IPursuitView(pursuit).IsPerpBusted() || IPursuitView(pursuit).GetPursuitStatus() ==
                                   PursuitStatus::Busted);
    const IPursuitView nativePursuit(active ? pursuit : nullptr);
    // Use the same source for the native board, text overlay and diagnostics.
    const float backupSeconds = active ? m_backupComponent.BackupCountdownSeconds(pursuit, GetTickCount()) : 0.0f;

    // Override the stock model after its dispatcher. Board slot 5 is the
    // native BACKUP setter (0x568CC0); slot 7 is elapsed pursuit time.
    if (!board.SetModel(active, arrestProgress, busted, backupSeconds, unitCount))
    {
        return;
    }

    const bool validPursuit =
    nativePursuit.IsValid() &&
    GameMemory::IsReadable(pursuit, game::layout::PursuitRecentCopDestroyedType + sizeof(std::uint32_t));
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
                           ? nfs::IPerpetratorView::Find(
                               ISimableView(nativePursuit.GetTargetSimable()).GetVehicle()
                           ).GetHeat()
                           : 0.0f;
    hud.SetPursuitHeat(std::isfinite(heat) && heat >= 1.0f ? heat : 0.0f);

    // Pursuit Bounty shows the XP for arresting the focused suspect.
    // Only the first confirmed player arrest commits this reward.
    const bool showExperience = active && m_careerComponent.PoliceCareerMenu().HasActivePoliceCareer();
    const auto arrestExperience = showExperience ? PoliceCareerProgression::ArrestExperience(heat) : 0u;
    board.SetBounty(arrestExperience);
    if (showExperience)
    {
        static constexpr std::size_t kRewardTextCapacity = 32;
        char rewardText[kRewardTextCapacity]{};
        wsprintfA(rewardText, "%lu XP", static_cast<unsigned long>(arrestExperience));
        // Native pursuit-board bounty text (+0x9C), resolved anew each frame.
        nfs::CFEngPackage("HUD_SingleRace.fng").SetLiteralTextNode(game::hud::PursuitBountyText, rewardText);
    }

    if (active && !m_hud.GetState().m_bPursuitBoardLogged)
    {
        m_log("native pursuit board bound to focused AI-racer pursuit");
        m_hud.GetState().m_bPursuitBoardLogged = true;
    }
    else if (!active)
    {
        m_hud.GetState().m_bPursuitBoardLogged = false;
    }
}

void HudComponent::ApplyPursuitHud(CHudWidgetArray& hud)
{
    if (
    !m_pursuitComponent.PolicePlayerMode(nullptr, nullptr) || !m_pursuitComponent.PolicePlayerDrivingSessionActive() ||
    m_audioComponent.IsGameAudioPaused() || CPoliceHUD::IsServiceScreenActive())
    {
        m_hud.HideTargetPanel(hud);
        return;
    }
    m_hud.HidePlayerPursuitMeters(hud);
    UpdatePoliceHudPanel(hud);
}

bool HudComponent::ActivatePoliceHudPackage(void* manager, std::uint32_t category)
{
    if (!manager)
    {
        return false;
    }
    nfs::CFEngPackage policeHud("CopPlayerHUD.fng");
    if (policeHud.IsLoaded())
    {
        return true;
    }

    const auto loadPackage = reinterpret_cast<FEngLoadPackageFn>(GameMemory::Rebase(
        game::address::function::FEngLoadPackage
    ));
    if (!loadPackage)
    {
        return false;
    }
    return loadPackage(manager, policeHud.GetName(), category) != nullptr;
}

void HudComponent::TryActivatePendingPoliceHud()
{
    if (!m_pendingPoliceHudManager || !m_careerComponent.LzcResourceLoader().IsPoliceHudReady())
    {
        return;
    }
    if (!ActivatePoliceHudPackage(m_pendingPoliceHudManager, m_pendingPoliceHudCategory))
    {
        return;
    }
    m_pendingPoliceHudManager = nullptr;
    m_policeHudDeferredLogged = false;
    m_log("deferred CopPlayerHUD.fng activation completed on HUD tick");
}
} // namespace cpa::runtime
