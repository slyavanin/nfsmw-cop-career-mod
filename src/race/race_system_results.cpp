#include "race/race_system.hpp"
#include "race/police_race_results.hpp"
#include "game/game.hpp"
#include "pursuit/pursuit_constants.hpp"

#include <algorithm>

namespace cpa::runtime
{
bool CRaceSystem::HasPendingResults() const
{
    return m_race.m_results.HasPendingResults();
}

void CRaceSystem::ShowPendingPostRaceResults(CHudWidgetArray& hud)
{
    if (m_race.m_boss.briefingPending && !HasPendingResults())
    {
        m_race.m_boss.briefingPending = !g_pGame->pUI->pHUD->ShowBossOperationBriefing(hud);
    }
    const RacePresentationContext context{
        *g_pGame->pPlatform,
        *g_pGame->pWorld,
        *g_pGame->pPlayer,
        *g_pGame->pUI,
        *g_pGame->pSound,
        *g_pGame->pUI->pHUD,
        GetCurrentObjective()
    };
    m_race.m_results.Update(hud, m_race.m_boss, context);
}

CRaceSystem::RaceResultPublication CRaceSystem::PublishResolvedOpponents(
    const nfs::GRaceStatusView& raceStatus,
    native::ISimable* playerSimable
)
{
    RaceResultPublication publication;
    // Native bust flags can arrive before our active-pursuit callback.
    // Publish the same roster that the objective used to decide victory.
    for (int index = 0; index < raceStatus.GetRacerCount(); ++index)
    {
        const auto racer = raceStatus.GetRacer(index);
        native::ISimable* simable = racer.GetSimable();
        if (!simable || simable == playerSimable)
        {
            continue;
        }
        if (racer.IsBusted() || m_race.IsArrestedOpponent(raceStatus.GetParameters(), simable))
        {
            m_race.AddArrestedOpponent(raceStatus.GetParameters(), simable);
            if (racer.PublishBustedDidNotFinish())
            {
                if (m_race.m_boss.opponentBin)
                {
                    // The native comparator prioritizes Finished before
                    // busted/DNF. An arrested boss must remain unfinished.
                    racer.PublishDidNotFinish();
                }
                ++publication.arrested;
            }
        }
    }
    for (int index = 0; index < m_race.GetFinishedOpponentCount(); ++index)
    {
        native::ISimable* finisher = m_race.GetFinishedOpponent(index);
        const auto racer = raceStatus.FindRacer(finisher);
        if (racer.PublishFinished())
        {
            ++publication.finished;
        }
    }
    return publication;
}

void CRaceSystem::CommitCareerResult(const nfs::GRaceStatusView& raceStatus, bool victory)
{
    PoliceCampaignResult campaignResult{};
    if (raceStatus.GetContext() == nfs::RaceContext::Career && g_pGame->pCareer->HasActivePoliceCareer())
    {
        const int arrestedCount = m_race.GetRules().GetArrestedCount();
        const int escapedCount = m_race.GetFinishedOpponentCount();
        campaignResult = g_pGame->pCareer->GetPoliceCareerProfile().RecordRaceResult(
            m_race.m_profileIdentity,
            m_race.GetInterval(),
            victory,
            static_cast<std::uint8_t>(std::min(std::max(arrestedCount, 0), kMaximumCampaignResultCount)),
            static_cast<std::uint8_t>(std::min(std::max(escapedCount, 0), kMaximumCampaignResultCount)),
            victory ? raceStatus.GetCareerCashReward() : 0u,
            static_cast<std::uint8_t>(m_race.m_boss.opponentBin),
            victory && raceStatus.IsFinalBossRace());
        if (campaignResult.bChanged)
        {
            static constexpr std::size_t kCampaignLineCapacity = 320;
            char campaignLine[kCampaignLineCapacity]{};
            wsprintfA(
                campaignLine,
                "Police Career result committed: victory=%ld " "case=%u operation=%u regular=%ld warrant=%ld "
                "caseClosed=%ld campaignComplete=%ld " "experienceAwarded=%lu nextCaseBin=%u",
                victory ? 1L : 0L,
                static_cast<unsigned>(campaignResult.nCaseIndex),
                static_cast<unsigned>(campaignResult.nOperationIndex),
                campaignResult.bRegularOperationCompleted ? 1L : 0L,
                campaignResult.bWarrantCompleted ? 1L : 0L,
                campaignResult.bCaseClosed ? 1L : 0L,
                campaignResult.bCampaignCompleted ? 1L : 0L,
                static_cast<unsigned long>(campaignResult.nAwardedExperience),
                static_cast<unsigned>(campaignResult.nNewCurrentBin)
            );
            g_pGame->pPlatform->LogMessage(campaignLine);
        }
    }
}

void CRaceSystem::FinalizePoliceRace(native::ISimable* playerSimable, bool victory)
{
    // A successful arrest uses the ordinary native rival-series victory.
    // Only failures retain the police notice and return-to-patrol path.
    const bool bossOperation = m_race.m_boss.opponentBin != 0 && !victory;
    if (bossOperation && !GetStatus().CanNotifyRaceAbandoned())
    {
        if (!m_race.m_boss.exitFailureLogged)
        {
            m_race.m_boss.exitFailureLogged = true;
            g_pGame->pPlatform->LogMessage("police boss operation finalization deferred: unsupported native exit");
        }
        return;
    }
    if (!g_pGame->pPlatform->pMemory->IsReadable(playerSimable) || !GetStatus().FindRacer(playerSimable).IsValid() ||
        m_race.GetRuntime().m_bResolutionInProgress || !m_race.GetRules().IsRunning() || (
            victory && !bossOperation && !g_pGame->pPlatform->GetHooks().m_pNotifyRaceFinished))
    {
        return;
    }

    g_pGame->pPursuit->CompleteRacePursuit(victory);

    m_race.GetRuntime().m_bResolutionInProgress = true;

    // Publish arrested opponents into GRaceStatus without re-entering the
    // finish-line function with a Simable already transitioned by
    // CommitRacerBust. The latter queues an invalid asynchronous frontend
    // operation and crashes after this function returns.
    const nfs::GRaceStatusView raceStatus = GetStatus();
    const auto publication = PublishResolvedOpponents(raceStatus, playerSimable);
    // Every victory, including a boss arrest, passes through the player
    // finish notifier to credit the native event and rival series.
    // The ordinary winning post-race flow is a separate script action,
    // dispatched afterwards at HUD handoff. Busted opponents must never enter
    // the finish notifier.
    const bool directResult = bossOperation || !victory;
    // Keep PlayerCar unfinished in a boss operation. Publishing Finished
    // would let AllRacersDone enter the stock standings during our notice.
    const bool playerPublished = bossOperation || (directResult && PoliceRaceResults::Publish(
                                                       raceStatus,
                                                       playerSimable,
                                                       victory
                                                   ));
    const bool raceClosed = directResult && playerPublished && raceStatus.SetActivelyRacing(false);
    if (directResult && !raceClosed)
    {
        m_race.GetRuntime().m_bResolutionInProgress = false;
        g_pGame->pPlatform->LogMessage("police result publication failed; completion deferred");
        return;
    }
    // Protect the committed event before career callbacks can re-enter native flow.
    m_race.m_results.RecordCompletion(raceStatus.GetParameters(), victory && !bossOperation ? playerSimable : nullptr);

    if (bossOperation && m_race.m_boss.result == BossOperationResult::None)
    {
        m_race.m_boss.result = victory ? BossOperationResult::Arrested : BossOperationResult::Escaped;
    }
    m_race.m_boss.briefingPending = false;
    CommitCareerResult(raceStatus, victory);
    m_race.m_results.BeginPresentation(victory, bossOperation);
    m_race.GetRuntime().m_bResolutionInProgress = false;
    m_race.GetRules().MarkFinalized();
    const PoliceRaceResultEvent result{
        victory,
        m_race.GetRules().GetArrestedCount(),
        m_race.GetFinishedOpponentCount(),
        m_race.GetRules().GetOpponentCount(),
        g_pGame->pCareer->GetPoliceCareerProfile().GetState().nExperience
    };
    m_listeners.NotifyListeners(
        [&result](IRaceListener& listener)
        {
            listener.OnPoliceRaceResult(result);
        }
    );

    // The frontend consumes the summary asynchronously. Preserve the
    // event-scoped finish roster until GRaceStatus leaves this world;
    // otherwise the finished racers become valid pursuit targets again
    // during the transition.
    static constexpr std::size_t kLineCapacity = 352;
    char line[kLineCapacity]{};
    wsprintfA(
        line,
        "police %s objective finalized: " "player=%p nativeVictoryPending=%ld " "playerPublished=%ld raceClosed=%ld "
        "publishedArrests=%ld publishedFinishers=%ld " "arrested=%ld/%ld",
        victory ? "victory" : "failure",
        playerSimable,
        victory && !bossOperation ? 1L : 0L,
        playerPublished ? 1L : 0L,
        raceClosed ? 1L : 0L,
        publication.arrested,
        publication.finished,
        m_race.GetRules().GetArrestedCount(),
        m_race.GetRules().GetOpponentCount()
    );
    g_pGame->pPlatform->LogMessage(line);
}
} // namespace cpa::runtime
