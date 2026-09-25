#include "race/race_results_presentation.hpp"
#include "race/police_race_results.hpp"
#include "race/race_constants.hpp"
#include "race/race_status.hpp"
#include "game/platform_system.hpp"
#include "world/world_system.hpp"
#include "player/player_system.hpp"
#include "frontend/frontend_system.hpp"
#include "audio/sound_system.hpp"

#include <cstdio>
#include <limits>

namespace cpa::runtime
{
namespace
{
nfs::GRaceStatusView ReadStatus(const RacePresentationContext& context)
{
    return context.platform.pMemory->ImageBase() ? nfs::GRaceStatusView::Get() : nfs::GRaceStatusView{};
}
} // namespace

void RaceResultsPresentation::Reset()
{
    *this = {};
}

void RaceResultsPresentation::BeginObjective()
{
    m_completedEvent = nullptr;
    m_finishNotified = false;
}

void RaceResultsPresentation::RecordCompletion(native::GRaceParameters* event, native::ISimable* victoryPlayer)
{
    m_completedEvent = event;
    m_pendingPlayer = victoryPlayer;
    m_pendingEvent = victoryPlayer ? event : nullptr;
}

void RaceResultsPresentation::BeginPresentation(bool victory, bool bossFailure)
{
    m_messageAt = 0;
    m_stage = bossFailure
                  ? RacePresentationStage::BossMessage
                  : victory
                  ? RacePresentationStage::VictoryFinish
                  : RacePresentationStage::DefeatMessage;
}

bool RaceResultsPresentation::HasPendingResults() const
{
    return m_stage != RacePresentationStage::Idle;
}

bool RaceResultsPresentation::IsCompletedEvent(native::GRaceParameters* event) const
{
    return m_completedEvent && m_completedEvent == event;
}

void RaceResultsPresentation::Update(
    nfs::CHudWidgetArray& hud,
    BossOperationState& boss,
    const RacePresentationContext& context
)
{
    switch (m_stage)
    {
    case RacePresentationStage::Idle:
        return;
    case RacePresentationStage::BossMessage:
    case RacePresentationStage::BossDelay:
        ShowBossResult(hud, boss, context);
        return;
    case RacePresentationStage::VictoryFinish:
        DispatchVictory(boss, context);
        return;
    case RacePresentationStage::VictoryPhoto:
        if (!WaitForPhoto(boss, context))
        {
            return;
        }
        break;
    case RacePresentationStage::DefeatMessage:
    case RacePresentationStage::DefeatDelay:
    case RacePresentationStage::Results:
        break;
    }
    // This call may destroy hud. Never access it after the handoff.
    ShowResults(hud, context);
}

void RaceResultsPresentation::ShowBossResult(
    nfs::CHudWidgetArray& hud,
    BossOperationState& boss,
    const RacePresentationContext& context
)
{
    const auto race = ReadStatus(context);
    if (race.GetParameters() != m_completedEvent || context.world.IsLoading() || race.IsFreeroam())
    {
        m_stage = RacePresentationStage::Idle;
        boss.result = BossOperationResult::None;
        return;
    }
    if (context.sound.IsGameAudioPaused())
    {
        return;
    }
    const DWORD now = GetTickCount();
    if (m_stage == RacePresentationStage::BossMessage)
    {
        const char* english = "SUSPECT IN CUSTODY. OPERATION COMPLETE.";
        const wchar_t* russian = L"Подозреваемый задержан. Операция завершена.";
        switch (boss.result)
        {
        case BossOperationResult::Escaped:
            english = "SUSPECT EVADED. OPERATION FAILED.";
            russian = L"Подозреваемый скрылся. Операция провалена.";
            break;
        case BossOperationResult::UnitDisabled:
            english = "PATROL VEHICLE DISABLED. OPERATION FAILED.";
            russian = L"Патрульный автомобиль выведен из строя. Операция провалена.";
            break;
        default:
            break;
        }
        if (!hud.GetGenericMessage().RequestLocalized(english, russian, std::numeric_limits<int>::max()))
        {
            return;
        }
        m_stage = RacePresentationStage::BossDelay;
        m_messageAt = now;
        return;
    }
    if (now - m_messageAt < kBossResultMessageDurationMs)
    {
        return;
    }
    // Commit happened once in FinalizePoliceRace. Never recalculate the
    // result or replay awards when the frontend transition needs a retry.
    if (race.NotifyRaceAbandoned())
    {
        m_stage = RacePresentationStage::Idle;
        context.platform.LogMessage(
            "police boss operation: return to patrol requested; native rival standings bypassed"
        );
    }
    else if (!boss.exitFailureLogged)
    {
        boss.exitFailureLogged = true;
        context.platform.LogMessage("police boss operation: native exit unavailable; result retained");
    }
    return;
}

void RaceResultsPresentation::DispatchVictory(BossOperationState& boss, const RacePresentationContext& context)
{
    native::ISimable* player = m_pendingPlayer;
    native::GRaceParameters* event = m_pendingEvent;
    m_pendingPlayer = nullptr;
    m_pendingEvent = nullptr;
    m_stage = RacePresentationStage::Idle;
    const auto race = ReadStatus(context);
    if (race.GetParameters() == event && player == context.player.GetSimable().GetNativeObject() && race.
        FindRacer(player).IsValid() && context.platform.Hooks().m_pNotifyRaceFinished)
    {
        const bool arrestQuota = context.objective.requiredArrests > 0 && !race.GetBlacklistOpponentBin();
        if ((boss.opponentBin || arrestQuota) && !PoliceRaceResults::Publish(race, player, true))
        {
            m_pendingPlayer = player;
            m_pendingEvent = event;
            m_stage = RacePresentationStage::VictoryFinish;
            return;
        }
        if (!m_finishNotified)
        {
            m_finishNotified = true;
            context.platform.LogMessage("police victory dispatched through native player finish");
            context.platform.Hooks().m_pNotifyRaceFinished(player);
        }
        // Native finish processing may rank escaped racers ahead of us.
        // Restore the arrest-based result before opening the results UI.
        if (arrestQuota && race.GetParameters() == event && player == context.player.GetSimable().GetNativeObject() && !
            PoliceRaceResults::Publish(race, player, true))
        {
            m_pendingPlayer = player;
            m_pendingEvent = event;
            m_stage = RacePresentationStage::VictoryFinish;
            return;
        }
        const bool needsCareerWin = boss.opponentBin || (arrestQuota && race.GetContext() == nfs::RaceContext::Career);
        if (needsCareerWin && race.GetParameters() == event && player == context.player.GetSimable().GetNativeObject())
        {
            // PhotoFinish and published rankings do not themselves record
            // completion in the native career event database.
            if (!PoliceRaceResults::EnsureCareerWin(race, player))
            {
                if (!boss.exitFailureLogged)
                {
                    boss.exitFailureLogged = true;
                    context.platform.LogMessage(
                        "police career victory deferred: native event win flag is missing; finish/rewards will not be "
                        "replayed"
                    );
                }
                m_pendingPlayer = player;
                m_pendingEvent = event;
                m_stage = RacePresentationStage::VictoryFinish;
                return;
            }
            context.platform.LogMessage("police career victory: native event win flag verified before PhotoFinish");
        }
        // Complete the actual boss activity so the owning scenario can
        // select its next event and run the post-race presentation.
        const auto finishedRace = ReadStatus(context);
        if (finishedRace.GetParameters() == event && player == context.player.GetSimable().GetNativeObject() &&
            finishedRace.FindRacer(player).IsFinished())
        {
            m_photoEvent = event;
            m_photoSeen = false;
            m_stage = RacePresentationStage::VictoryPhoto;
            std::uint32_t queuedActivityKey = 0u;
            const bool queued = boss.opponentBin
                                    ? PoliceRaceResults::QueueBossVictory(finishedRace, player, queuedActivityKey)
                                    : finishedRace.ShowWinningPostRaceScreen();
            if (!queued)
            {
                m_photoEvent = nullptr;
                m_stage = RacePresentationStage::Results;
                if (boss.opponentBin)
                {
                    m_pendingPlayer = player;
                    m_pendingEvent = event;
                    m_stage = RacePresentationStage::VictoryFinish;
                    if (!boss.exitFailureLogged)
                    {
                        boss.exitFailureLogged = true;
                        context.platform.LogMessage(
                            "police boss post-race entry unavailable; victory retained for retry"
                        );
                    }
                    return;
                }
            }
            else
            {
                m_photoSeen = context.frontend.GetPackage("InGamePhotoMaster.fng").IsLoaded();
            }
            if (queued && boss.opponentBin)
            {
                char line[160]{};
                std::snprintf(
                    line,
                    sizeof(line),
                    "police boss placement queued: activity=%08X player=%p rank=1; awaiting native event transition",
                    static_cast<unsigned int>(queuedActivityKey),
                    static_cast<void*>(player)
                );
                context.platform.LogMessage(line);
                return;
            }
            context.platform.LogMessage(
                queued
                    ? "police victory PhotoFinish invoked; awaiting photo close"
                    : "police victory photo unavailable; results pending"
            );
        }
        else
        {
            context.platform.LogMessage("police victory presentation skipped: finish changed race/player");
        }
    }
    else
    {
        context.platform.LogMessage("police victory discarded: race/player changed before HUD handoff");
    }
    return;
}

bool RaceResultsPresentation::WaitForPhoto(const BossOperationState& boss, const RacePresentationContext& context)
{
    const auto race = ReadStatus(context);
    if (race.GetParameters() != m_photoEvent || race.IsFreeroam() || (boss.opponentBin && context.world.IsLoading()) ||
        context.frontend.GetPackage("PostRace_Results.fng").IsLoaded())
    {
        if (boss.opponentBin)
        {
            context.platform.LogMessage("police boss post-race handoff: native event transition observed");
        }
        m_photoEvent = nullptr;
        m_photoSeen = false;
        m_stage = RacePresentationStage::Idle;
        return false;
    }
    if (context.frontend.GetPackage("InGamePhotoMaster.fng").IsLoaded())
    {
        m_photoSeen = true;
        return false;
    }
    // Queue acceptance is not proof that the package ever appeared.
    // Wait for a loaded -> unloaded transition, never a guessed delay.
    if (!m_photoSeen)
    {
        return false;
    }
    if (boss.opponentBin)
    {
        // Closing either package is not completion. The native script
        // must load the selected event or leave racing mode. Keep the
        // handoff pending until that transition is observed above.
        return false;
    }
    m_photoEvent = nullptr;
    m_photoSeen = false;
    context.platform.LogMessage("police victory PhotoFinish closed; opening native race results");
    m_stage = RacePresentationStage::Results;
    return true;
}

void RaceResultsPresentation::ShowResults(nfs::CHudWidgetArray& hud, const RacePresentationContext& context)
{
    if (m_stage == RacePresentationStage::DefeatMessage)
    {
        const bool shown = hud.GetGenericMessage().RequestPoliceRaceDefeat();
        m_stage = shown ? RacePresentationStage::DefeatDelay : RacePresentationStage::Results;
        m_messageAt = GetTickCount();
        if (!shown)
        {
            context.platform.LogMessage("police defeat HUD message unavailable; opening results");
        }
    }
    if (m_stage == RacePresentationStage::DefeatDelay && GetTickCount() - m_messageAt < kRaceDefeatMessageDurationMs)
    {
        return;
    }

    // Clear first: EShowResults changes the frontend package immediately
    // and may prevent this HUD widget from receiving another tick.
    m_stage = RacePresentationStage::Idle;
    const bool shown = ReadStatus(context).ShowPostRaceResults();
    context.platform.LogMessage(
        shown ? "native PostRace_Results frontend opened" : "failed to construct native EShowResults event"
    );
}
} // namespace cpa::runtime
