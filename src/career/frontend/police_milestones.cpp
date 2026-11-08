#include "platform/sdk.hpp"
#include "career/frontend/police_milestones.hpp"
#include "platform/logger.hpp"

#include "game/game.hpp"
#include "career/frontend/milestone_menu.hpp"
#include <NFSMODSDK/Game.MW05/Career/Milestone.h>
#include <NFSMODSDK/Game.MW05/Career/GameManager.h>
#include <NFSMODSDK/Game.MW05/Frontend/FrontendDatabase.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>

namespace cpa::career
{
namespace
{
static_assert(PoliceMilestoneCount <= nfs::MilestoneMenuPresentation::Capacity);
unsigned locationSequence = 0u;

struct PendingPursuit
{
    std::uint32_t profile = 0;
    std::uint8_t bin = 0;
    std::uint32_t requestedAt = 0;
} pending;

bool IsActive()
{
    return g_pGame->pCareer->HasActivePoliceCareer()
        && g_pGame->pCareer->GetPoliceCareerProfile().HasActivePoliceProfile();
}

std::string GetText(const char* english, const wchar_t* russian)
{
    char buffer[1024]{};
    const auto& language = *g_pGame->pUI->pLanguage;
    if (language.IsLanguage(mw05::frontend_language::Russian) && language.EncodeText(russian, buffer, sizeof(buffer)))
    {
        return buffer;
    }
    return english;
}

std::string GetTitle(unsigned index)
{
    switch (static_cast<PoliceMilestone>(index))
    {
    case PoliceMilestone::Arrest:
        return GetText("Arrest", L"Задержание");
    case PoliceMilestone::QuickArrest:
        return GetText("Rapid interception", L"Быстрый перехват");
    case PoliceMilestone::Heat:
        return GetText("Dangerous suspect", L"Опасный нарушитель");
    case PoliceMilestone::RepeatArrests:
        return GetText("Patrol duty", L"Патрульная служба");
    case PoliceMilestone::CleanArrest:
        return GetText("No units lost", L"Без потерь");
    }
    return GetText("Service milestones", L"Служебные задания");
}

void Present(unsigned index, nfs::MilestoneMenuPresentation& model)
{
    model.icon = index == static_cast<unsigned>(PoliceMilestone::QuickArrest)
                     ? nfs::MilestoneIcon::QuickArrest
                     : index == static_cast<unsigned>(PoliceMilestone::Heat)
                     ? nfs::MilestoneIcon::Heat
                     : nfs::MilestoneIcon::Arrest;
    const auto state = g_pGame->pCareer->GetPoliceCareerProfile().GetState();
    const auto caseIndex = PoliceCampaignDirector::GetCaseIndexForBin(state.nCurrentBin);
    const auto requirements = PoliceCampaignDirector::GetMilestoneRequirements(state.nCurrentBin);
    const auto count = PoliceCampaignDirector::GetCompletedMilestones(state, caseIndex);
    model.locationBin = caseIndex < PoliceCampaignCaseCount ? state.nCurrentBin - 1u : 0u;
    for (unsigned i = 0; i < PoliceMilestoneCount; ++i)
    {
        model.completed[i] = caseIndex < PoliceCampaignCaseCount && (state.nMilestoneMasks[caseIndex] & (1u << i));
    }
    std::snprintf(model.title, sizeof(model.title), "%s", GetTitle(index).c_str());
    std::snprintf(
        model.progress,
        sizeof(model.progress),
        "%s: %u/%u",
        GetText("Milestones", L"Задания").c_str(),
        static_cast<unsigned>(count),
        static_cast<unsigned>(PoliceCampaignDirector::GetMilestoneRequirements(state.nCurrentBin).requiredMilestones)
    );
    if (caseIndex >= PoliceCampaignCaseCount)
    {
        std::snprintf(
            model.description,
            sizeof(model.description),
            "%s",
            GetText("All cases closed.", L"Все дела закрыты.").c_str()
        );
        return;
    }
    std::string description;
    char english[512]{};
    wchar_t russian[512]{};
    switch (static_cast<PoliceMilestone>(index))
    {
    case PoliceMilestone::Arrest:
        description = GetText(
            "Arrest a suspect while taking part in the pursuit.",
            L"Задержите нарушителя, участвуя в его преследовании."
        );
        break;
    case PoliceMilestone::QuickArrest:
        std::snprintf(
            english,
            sizeof(english),
            "Arrest %u suspects, each within %u seconds of joining their pursuit. Progress: %u/%u.",
            static_cast<unsigned>(requirements.quickArrests),
            static_cast<unsigned>(requirements.maximumSeconds),
            static_cast<unsigned>(state.nQuickMilestoneArrests[caseIndex]),
            static_cast<unsigned>(requirements.quickArrests)
        );
        std::swprintf(
            russian,
            512,
            L"Задержите %u нарушителей, каждого за %u секунд с начала его погони. Прогресс: %u/%u.",
            static_cast<unsigned>(requirements.quickArrests),
            static_cast<unsigned>(requirements.maximumSeconds),
            static_cast<unsigned>(state.nQuickMilestoneArrests[caseIndex]),
            static_cast<unsigned>(requirements.quickArrests)
        );
        description = GetText(english, russian);
        break;
    case PoliceMilestone::Heat:
        std::snprintf(
            english,
            sizeof(english),
            "Arrest a suspect at Heat %u or higher.",
            static_cast<unsigned>(requirements.minimumHeat)
        );
        std::swprintf(
            russian,
            512,
            L"Задержите нарушителя с уровнем розыска %u или выше.",
            static_cast<unsigned>(requirements.minimumHeat)
        );
        description = GetText(english, russian);
        break;
    case PoliceMilestone::RepeatArrests:
        std::snprintf(
            english,
            sizeof(english),
            "Arrest %u suspects in this case. Progress: %u/%u.",
            static_cast<unsigned>(requirements.arrests),
            static_cast<unsigned>(state.nMilestoneArrests[caseIndex]),
            static_cast<unsigned>(requirements.arrests)
        );
        std::swprintf(
            russian,
            512,
            L"Задержите %u нарушителей в рамках этого дела. Прогресс: %u/%u.",
            static_cast<unsigned>(requirements.arrests),
            static_cast<unsigned>(state.nMilestoneArrests[caseIndex]),
            static_cast<unsigned>(requirements.arrests)
        );
        description = GetText(english, russian);
        break;
    case PoliceMilestone::CleanArrest:
        std::snprintf(
            english,
            sizeof(english),
            "Arrest after at least %u seconds without losing a police unit.",
            static_cast<unsigned>(requirements.cleanSeconds)
        );
        std::swprintf(
            russian,
            512,
            L"Задержите нарушителя после как минимум %u секунд без потерь полиции.",
            static_cast<unsigned>(requirements.cleanSeconds)
        );
        description = GetText(english, russian);
        break;
    default:
        break;
    }
    std::snprintf(
        english,
        sizeof(english),
        " Complete any %u. Only the assignment selected before the pursuit counts.",
        static_cast<unsigned>(requirements.requiredMilestones)
    );
    std::swprintf(
        russian,
        512,
        L" Выполните любые %u. Засчитывается задание, выбранное до погони.",
        static_cast<unsigned>(requirements.requiredMilestones)
    );
    description += GetText(english, russian);
    std::snprintf(model.description, sizeof(model.description), "%s", description.c_str());
    const bool complete = index < PoliceMilestoneCount && model.completed[index];
    std::snprintf(
        model.status,
        sizeof(model.status),
        "%s",
        complete
            ? GetText("Completed", L"Выполнено").c_str()
            : GetText("Enter to start pursuit", L"Enter — начать погоню").c_str()
    );
}

std::uint32_t ResolveMilestoneLocation(unsigned opponentBin)
{
    if (opponentBin < 1u || opponentBin > 15u)
    {
        return 0u;
    }
    // City access belongs to the native racer story, not the police sidecar.
    // Lower bins are later in the story; never borrow a locked city's start.
    unsigned storyBin = 0u;
    if (!nfs::FrontendDatabase::Get().GetUserProfile().ReadCurrentBin(storyBin) || storyBin > 15u)
    {
        return 0u;
    }
    opponentBin = std::max(opponentBin, storyBin);
    const auto milestones = nfs::GManager::Get();
    std::vector<std::uint32_t> events;
    const auto count = milestones.GetMilestoneCount();
    for (unsigned i = 0; i < count; ++i)
    {
        const auto milestone = milestones.GetMilestone(i);
        const auto bin = milestone.GetOpponentBin();
        if (bin < opponentBin || bin > 15u)
        {
            continue;
        }
        const auto event = milestone.GetEventKey();
        if (!event || std::find(events.begin(), events.end(), event) != events.end())
        {
            continue;
        }
        float position[2]{};
        std::uint32_t district = 0u;
        if (milestones.GetEventMapLocation(event, position, district))
        {
            events.push_back(event);
        }
    }
    // Advance only after successful launch. Preview and Enter resolve the
    // same event, and no native record pointer is retained between callbacks.
    return events.empty() ? 0u : events[locationSequence % events.size()];
}

bool Select(unsigned index, const char* package)
{
    auto& profile = g_pGame->pCareer->GetPoliceCareerProfile();
    const auto state = profile.GetState();
    const auto caseIndex = PoliceCampaignDirector::GetCaseIndexForBin(state.nCurrentBin);
    if (index >= PoliceMilestoneCount || caseIndex >= PoliceCampaignCaseCount || (
            state.nMilestoneMasks[caseIndex] & (1u << index)))
    {
        return false;
    }
    if (pending.profile && (pending.profile != profile.GetActiveIdentity() || pending.bin != state.nCurrentBin ||
                            GetTickCount() - pending.requestedAt > 120000u))
    {
        pending = {};
    }
    if (g_pGame->pPursuit->ReadStatus().IsActive() || g_pGame->pPursuit->ReadStatus().IsJoining())
    {
        nfs::OkDialog dialog;
        dialog.id = "finish_current_pursuit";
        dialog.ownerPackage = package;
        dialog.text = GetText("Finish the current pursuit first.", L"Сначала завершите текущую погоню.").c_str();
        dialog.onOk = [](void*) {}; // Informational: close without a gameplay action.
        dialog.onDismiss = dialog.onOk;
        g_pGame->pUI->pDialogs->ShowOk(dialog);
        return true;
    }
    // Reopening the menu cancels an attempt still waiting for a racer. Never
    // swallow Enter while its gameplay-only timeout is stopped by this menu.
    pending = {};
    g_pGame->pWorld->GetPopulation().ReleaseMilestoneRacer();
    const auto identity = profile.GetActiveIdentity();
    if (!identity)
    {
        return false;
    }
    if (!nfs::LaunchPursuitLocation(package, ResolveMilestoneLocation(state.nCurrentBin - 1u)))
    {
        nfs::OkDialog dialog;
        dialog.id = "milestone_launch_unavailable";
        dialog.ownerPackage = package;
        dialog.text = GetText("Unable to start this pursuit right now.", L"Сейчас не удалось начать погоню.").c_str();
        dialog.onOk = [](void*) {}; // Informational: close without a gameplay action.
        dialog.onDismiss = dialog.onOk;
        g_pGame->pUI->pDialogs->ShowOk(dialog);
        return true; // A dialog now owns focus.
    }
    ++locationSequence;
    profile.TrackMilestone(static_cast<std::uint8_t>(index));
    pending = {identity, state.nCurrentBin, GetTickCount()};
    return true; // The native transition can destroy the menu.
}

bool CanChallengeWarrant(unsigned opponentBin, bool raceWinsComplete)
{
    const auto state = g_pGame->pCareer->GetPoliceCareerProfile().GetState();
    if (opponentBin < 1u || opponentBin > 15u)
    {
        return false;
    }
    // Only the active case can open a rival challenge. Completed opponents
    // remain viewable in the blacklist, but cannot be challenged again.
    if (state.nCampaignCompleted)
    {
        return false;
    }
    if (!raceWinsComplete)
    {
        return false;
    }
    if (opponentBin + 1u != state.nCurrentBin)
    {
        // A police victory can commit before the native rival series advances.
        // Permit that one outstanding native rival after a failed continuation;
        // never rewrite the sidecar or grant access to a future opponent.
        unsigned storyBin = 0u;
        if (opponentBin != state.nCurrentBin || !nfs::FrontendDatabase::Get().GetUserProfile().ReadCurrentBin(
                storyBin
            ) || storyBin != opponentBin)
        {
            return false;
        }
    }
    const auto caseBin = static_cast<std::uint8_t>(opponentBin + 1u);
    const auto index = PoliceCampaignDirector::GetCaseIndexForBin(caseBin);
    return index < PoliceCampaignCaseCount && PoliceCampaignDirector::GetCompletedMilestones(state, index) >=
           PoliceCampaignDirector::GetMilestoneRequirements(caseBin).requiredMilestones && state.nCaseExperience[index] >=
           PoliceCampaignDirector::GetRequiredCaseExperience(caseBin);
}

void StartBountyPursuit(const char* package, std::uint32_t event)
{
    auto& profile = g_pGame->pCareer->GetPoliceCareerProfile();
    if (g_pGame->pPursuit->ReadStatus().IsActive() || g_pGame->pPursuit->ReadStatus().IsJoining())
    {
        nfs::OkDialog dialog;
        dialog.id = "finish_current_pursuit";
        dialog.ownerPackage = package;
        dialog.text = GetText("Finish the current pursuit first.", L"Сначала завершите текущую погоню.").c_str();
        dialog.onOk = [](void*) {}; // Informational: close without a gameplay action.
        dialog.onDismiss = dialog.onOk;
        g_pGame->pUI->pDialogs->ShowOk(dialog);
        return;
    }
    const auto identity = profile.GetActiveIdentity();
    const auto bin = profile.GetState().nCurrentBin;
    if (!identity)
    {
        return;
    }
    if (!nfs::LaunchPursuitLocation(package, event))
    {
        return;
    }
    g_pGame->pWorld->GetPopulation().ReleaseMilestoneRacer();
    profile.TrackMilestone(0xFFu); // Bounty earns case XP, not a stale assignment.
    pending = {identity, bin, GetTickCount()};
}

void ShowOverview(const char* name, unsigned opponentBin)
{
    if (opponentBin < 1u || opponentBin > 15u)
    {
        return;
    }
    const auto state = g_pGame->pCareer->GetPoliceCareerProfile().GetState();
    // The blacklist overview belongs to the selected rival, including when
    // browsing ahead or returning to a previous, completed case.
    const auto caseBin = static_cast<std::uint8_t>(opponentBin + 1u);
    const auto index = PoliceCampaignDirector::GetCaseIndexForBin(caseBin);
    if (index >= PoliceCampaignCaseCount)
    {
        return;
    }
    const auto completed = static_cast<unsigned>(PoliceCampaignDirector::GetCompletedMilestones(state, index));
    const auto required = PoliceCampaignDirector::GetMilestoneRequirements(caseBin).requiredMilestones;
    const auto requiredXP = PoliceCampaignDirector::GetRequiredCaseExperience(caseBin);
    const nfs::MilestoneOverviewScreen screen(name);
    screen.SetMilestones(GetText("Service milestones", L"Служебные задания").c_str(), completed, required);
    screen.SetChecks(completed >= required, state.nCaseExperience[index] >= requiredXP);
    screen.SetExperience(GetText("Case XP", L"Опыт по делу").c_str(), state.nCaseExperience[index], requiredXP);
}
} // namespace

bool InstallPoliceMilestones()
{
    return nfs::InstallMilestoneMenu(
        {
            &IsActive,
            &Present,
            &Select,
            &CanChallengeWarrant,
            &ShowOverview,
            &StartBountyPursuit,
            static_cast<unsigned>(PoliceMilestoneCount),
            &ResolveMilestoneLocation
        }
    );
}

void CancelMilestonePursuit()
{
    pending = {};
    g_pGame->pWorld->GetPopulation().ReleaseMilestoneRacer();
    g_pGame->pCareer->GetPoliceCareerProfile().TrackMilestone(0xFFu);
}

bool HasPendingMilestonePursuit()
{
    const auto& profile = g_pGame->pCareer->GetPoliceCareerProfile();
    return pending.profile && profile.GetActiveIdentity() == pending.profile && profile.GetState().nCurrentBin == pending.bin;
}

bool UpdateMilestonePursuit(native::IVehicle* vehicle, native::ISimable* simable, std::uint32_t now)
{
    if (!pending.profile)
    {
        return false;
    }
    auto& profile = g_pGame->pCareer->GetPoliceCareerProfile();
    auto& population = g_pGame->pWorld->GetPopulation();
    if (!IsActive() || profile.GetActiveIdentity() != pending.profile || profile.GetState().nCurrentBin != pending.bin)
    {
        pending = {};
        population.ReleaseMilestoneRacer();
        return false;
    }
    if (g_pGame->pWorld->IsLoading() || !g_pGame->pWorld->IsAvailable() || g_pGame->pSound->IsGameAudioPaused() ||
        g_pGame->pUI->pFrontend->IsServiceScreenActive())
    {
        return true;
    }
    if (!g_pGame->pRace->GetStatus().IsFreeroam())
    {
        // Relocation may expose a transitional play mode before free roam.
        if (!g_pGame->pRace->GetStatus().IsRacing())
        {
            return true;
        }
        pending = {};
        population.ReleaseMilestoneRacer();
        return false;
    }
    const auto reserved = population.GetMilestoneRacer();
    const auto racer = g_pGame->pWorld->ResolveVehicle(reserved);
    if (g_pGame->pPursuit->ReadStatus().IsActive())
    {
        // Success means this exact prepared racer, not any concurrent pursuit.
        if (racer.IsValid() && g_pGame->pPursuit->ReadStatus().activeTarget == racer.GetSimable().GetNativeObject()
            && g_pGame->pPursuit->ReadStatus().activeWorldGeneration == reserved.generation)
        {
            pending = {};
            population.ReleaseMilestoneRacer();
            NFSLog("milestone prepared racer pursuit confirmed");
        }
        return true;
    }
    if (g_pGame->pPursuit->ReadStatus().IsJoining())
    {
        return true;
    }
    if (g_pGame->pPursuit->ReadStatus().HasJoinFailed())
    {
        // Membership has already rolled back the native request. Consume its
        // cooldown here so ordinary detection cannot select a different racer.
        g_pGame->pPursuit->RefreshJoinRetry(now);
        return true;
    }
    population.RequestMilestoneRacer(); // Idempotent until confirmed or cancelled.
    if (!racer.IsValid())
    {
        return true; // Loading and placement must finish first.
    }
    auto& targeting = *g_pGame->pPursuit->pTargeting;
    auto* target = targeting.FindPursuitTarget(racer.GetSimable().GetNativeObject());
    if (!target || target->worldGeneration != reserved.generation || !targeting.IsCurrentWorldTarget(*target))
    {
        return true;
    }
    if (target->arrestedInFreeRoam)
    {
        population.ReleaseMilestoneRacer();
        population.RequestMilestoneRacer();
        return true;
    }
    if (g_pGame->pPursuit->RequestJoin(vehicle, simable, *target))
    {
        g_pGame->pPursuit->SelectFocus(target->vehicle.GetNativeSimable());
    }
    return true;
}

nfs::PursuitMilestoneDisplay MilestoneHud()
{
    nfs::PursuitMilestoneDisplay display;
    // Race interceptions own the same HUD area. Returning an invisible model
    // also clears a milestone panel left over from the preceding free roam.
    if (g_pGame->pRace->GetStatus().IsRacing() || g_pGame->pRace->IsPoliceArrestRaceActive())
    {
        return display;
    }
    if (!IsActive() || !g_pGame->pPursuit->IsPlayerPursuitPresentationActive() || g_pGame->pUI->pFrontend->IsServiceScreenActive() ||
        g_pGame->pSound->IsGameAudioPaused())
    {
        return display;
    }
    const auto& profile = g_pGame->pCareer->GetPoliceCareerProfile();
    const auto state = profile.GetState();
    const auto caseIndex = PoliceCampaignDirector::GetCaseIndexForBin(state.nCurrentBin);
    const auto* target = g_pGame->pPursuit->GetActiveTarget();
    if (!target || caseIndex >= PoliceCampaignCaseCount || target->milestoneProfile != profile.GetActiveIdentity() ||
        target->milestoneBin != state.nCurrentBin || target->milestoneArrest.assignment >= PoliceMilestoneCount)
    {
        return display;
    }
    // Use the assignment captured on joining, not a later menu/profile selection.
    const auto assignment = target->milestoneArrest.assignment;
    const auto requirements = PoliceCampaignDirector::GetMilestoneRequirements(state.nCurrentBin);
    const auto pursuit = g_pGame->pPursuit->GetPursuit(target->pursuit);
    if (!pursuit.IsValid())
    {
        return display;
    }
    const auto completed = PoliceCampaignDirector::GetCompletedMilestones(state, caseIndex);
    display.visible = true;
    display.icons[0] = assignment == static_cast<unsigned>(PoliceMilestone::QuickArrest)
                           ? nfs::GetInGameMilestoneIcon(nfs::MilestoneIcon::QuickArrest)
                           : assignment == static_cast<unsigned>(PoliceMilestone::Heat)
                           ? nfs::GetInGameMilestoneIcon(nfs::MilestoneIcon::Heat)
                           : nfs::GetInGameMilestoneIcon(nfs::MilestoneIcon::Arrest);
    for (std::size_t i = 1; i < display.icons.size() && i <= completed; ++i)
    {
        display.icons[i] = nfs::GetInGameMilestoneIcon(nfs::MilestoneIcon::Completed);
        display.iconCompleted[i] = true;
    }
    std::snprintf(
        display.completed,
        sizeof(display.completed),
        "%u/%u",
        static_cast<unsigned>(completed),
        static_cast<unsigned>(PoliceCampaignDirector::GetMilestoneRequirements(state.nCurrentBin).requiredMilestones)
    );
    const bool done = (state.nMilestoneMasks[caseIndex] & (1u << assignment)) != 0;
    // Replaying an assignment does not clear its persistent completion state.
    display.iconCompleted[0] = done;
    const float elapsed = pursuit.GetPursuitDuration() - target->milestoneJoinedAt;
    const bool timed = target->milestoneJoinedAt >= 0.0f && std::isfinite(elapsed) && elapsed >= 0.0f;
    const float seconds = timed ? std::min(elapsed, 99999.0f) : 0.0f;
    const float arrest = pursuit.GetArrestProgress();
    const unsigned percent = std::isfinite(arrest)
                                 ? static_cast<unsigned>(std::clamp(arrest, 0.0f, 1.0f) * 100.0f)
                                 : 0u;
    auto text = [&](const char* english, const wchar_t* russian)
    {
        std::snprintf(display.progress, sizeof(display.progress), "%s", GetText(english, russian).c_str());
    };
    if (done)
    {
        text("Completed", L"Выполнено");
        return display;
    }
    switch (static_cast<PoliceMilestone>(assignment))
    {
    case PoliceMilestone::Arrest:
        std::snprintf(display.progress, sizeof(display.progress), "%s %u%%", GetText("Arrest", L"Арест").c_str(), percent);
        break;
    case PoliceMilestone::QuickArrest:
        if (!timed || seconds > requirements.maximumSeconds)
        {
            std::snprintf(
                display.progress,
                sizeof(display.progress),
                "%u/%u | %s",
                static_cast<unsigned>(state.nQuickMilestoneArrests[caseIndex]),
                static_cast<unsigned>(requirements.quickArrests),
                (timed ? GetText("Time expired", L"Время истекло") : GetText("Time unavailable", L"Время недоступно")).c_str()
            );
        }
        else
        {
            std::snprintf(
                display.progress,
                sizeof(display.progress),
                "%u/%u | %.0f/%.0f s | %u%%",
                static_cast<unsigned>(state.nQuickMilestoneArrests[caseIndex]),
                static_cast<unsigned>(requirements.quickArrests),
                seconds,
                requirements.maximumSeconds,
                percent
            );
        }
        break;
    case PoliceMilestone::Heat:
        {
            const float heat = target->lastPursuitHeat;
            if (!std::isfinite(heat))
            {
                text("Heat unavailable", L"Розыск недоступен");
            }
            else
            {
                std::snprintf(
                    display.progress,
                    sizeof(display.progress),
                    "%s %.0f/%.0f | %u%%",
                    GetText("Heat", L"Розыск").c_str(),
                    heat,
                    requirements.minimumHeat,
                    percent
                );
            }
            break;
        }
    case PoliceMilestone::RepeatArrests:
        std::snprintf(
            display.progress,
            sizeof(display.progress),
            "%u/%u | %s %u%%",
            static_cast<unsigned>(state.nMilestoneArrests[caseIndex]),
            static_cast<unsigned>(requirements.arrests),
            GetText("Arrest", L"Арест").c_str(),
            percent
        );
        break;
    case PoliceMilestone::CleanArrest:
        {
            const int losses = std::max(target->milestoneArrest.copsDestroyed, pursuit.GetNumCopsDestroyed());
            if (losses > 0)
            {
                text("Unit lost: failed", L"Потеря машины: провал");
            }
            else if (!timed || losses < 0)
            {
                text("Data unavailable", L"Данные недоступны");
            }
            else
            {
                std::snprintf(
                    display.progress,
                    sizeof(display.progress),
                    "%.0f/%.0f s | %u%%",
                    std::min(seconds, requirements.cleanSeconds),
                    requirements.cleanSeconds,
                    percent
                );
            }
            break;
        }
    }
    return display;
}

void NotifyMilestonesCompleted(std::uint8_t mask)
{
    for (unsigned i = 0; i < PoliceMilestoneCount; ++i)
    {
        if (mask & (1u << i))
        {
            g_pGame->pUI->pHUD->GetHud().QueueServiceNotice(
                (GetTitle(i) + "\n" + GetText("Milestone completed", L"Задание выполнено")).c_str()
            );
        }
    }
}
} // namespace cpa::career
