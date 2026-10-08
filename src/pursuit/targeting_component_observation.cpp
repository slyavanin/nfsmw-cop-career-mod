#include "pursuit/targeting_component.hpp"
#include "game/game.hpp"
#include "pursuit/pursuit_constants.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace cpa::runtime
{
using nfs::GRaceStatusView;

void TargetingComponent::SynchronizeRacerHeat()
{
    const GRaceStatusView race = g_pGame->pRace->GetStatus();
    const bool raceContext = race.IsRacing();
    const auto update = m_racerHeat.Synchronize(
        g_pGame->pPursuit->Pursuit().GetTargets(),
        g_pGame->pPursuit->Pursuit().TargetCount(),
        raceContext,
        raceContext ? race.GetMaximumHeatLevel() : 0.0f
    );
    if (update.m_nAssigned > 0 || update.m_nRangesUpdated > 0)
    {
        static constexpr std::size_t kLineCapacity = 224;
        char line[kLineCapacity]{};
        wsprintfA(
            line,
            "AI racer Heat synchronized: " "assigned=%ld rangesUpdated=%ld unchanged=%ld unavailable=%ld "
            "failed=%ld context=%s",
            update.m_nAssigned,
            update.m_nRangesUpdated,
            update.m_nUnchanged,
            update.m_nUnavailable,
            update.m_nFailed,
            raceContext ? "race" : "freeroam"
        );
        g_pGame->pPlatform->LogMessage(line);
    }
}

void TargetingComponent::RefreshNativePursuitState()
{
    for (int i = 0; i < g_pGame->pPursuit->Pursuit().TargetCount(); ++i)
    {
        auto& target = g_pGame->pPursuit->Pursuit().GetTargets()[i];
        if (target.milestonePursuit != target.pursuit)
        {
            target.milestonePursuit = target.pursuit;
            target.milestoneProfile = 0u;
            target.milestoneBin = 0u;
            target.milestoneJoinedAt = -1.0f;
            target.milestoneArrest = {};
        }
        if (!target.pursuit)
        {
            continue;
        }
        // Preserve the last live level before native arrest cleanup changes Heat.
        if (!cpa::nfs::IsCompletedPursuit(
            g_pGame->pPursuit->GetPursuit(target.pursuit).GetPursuitStatus(),
            g_pGame->pPursuit->GetPursuit(target.pursuit).IsPerpBusted()
        ))
        {
            const float heat = g_pGame->pAI->FindPerpetrator(g_pGame->pVehicles->GetVehicle(target.vehicle)).GetHeat();
            if (std::isfinite(heat) && heat >= 1.0f)
            {
                target.lastPursuitHeat = heat;
            }
        }
        const int nativeCopCount = g_pGame->pPursuit->GetPursuit(target.pursuit).GetNumCops();
        target.nativeCopCount = nativeCopCount >= 0 && nativeCopCount <= kMaxActiveVehicleComponents
                                    ? nativeCopCount
                                    : 0;
        const float cooldownSeconds = g_pGame->pPursuit->GetPursuit(target.pursuit).GetCoolDownTimeRemaining();
        target.cooldownSecondsRemaining = std::isfinite(cooldownSeconds) && cooldownSeconds >= 0.0f
                                              ? cooldownSeconds
                                              : 0.0f;
        const float elapsedSeconds = g_pGame->pPursuit->GetPursuit(target.pursuit).GetPursuitDuration();
        const auto nativePursuit = g_pGame->pPursuit->GetPursuit(target.pursuit);
        float observedSeconds = -1.0f;
        int observedLosses = -1;
        const bool statistics = nativePursuit.ReadOutcomeStatistics(observedSeconds, observedLosses) && std::isfinite(
                                    observedSeconds
                                ) && observedSeconds >= 0.0f;
        const bool live = nativePursuit.IsValid() && !nfs::IsCompletedPursuit(
                              nativePursuit.GetPursuitStatus(),
                              nativePursuit.IsPerpBusted()
                          );
        const bool playerParticipating = g_pGame->pPlayer->Session().IsActive() && g_pGame->pPlayer->Session().
                                         activeTarget == target.simable && g_pGame->pFrontend->PoliceCareerMenu().
                                         HasActivePoliceCareer() && g_pGame->pCareer->PoliceCareerProfile().
                                                                             HasActivePoliceProfile() &&
                                         // Free-roam pursuit starts do not establish a GRaceStatus career
                                         // context. Restrict that context check to actual races.
                                         (!g_pGame->pRace->GetStatus().IsRacing() || g_pGame->pRace->GetStatus().
                                          GetContext() == nfs::RaceContext::Career);
        if (live && playerParticipating && target.milestoneJoinedAt == -1.0f && statistics)
        {
            auto& profile = g_pGame->pCareer->PoliceCareerProfile();
            target.milestoneJoinedAt = observedSeconds;
            target.milestoneProfile = profile.ActiveIdentity();
            const auto state = profile.State();
            target.milestoneBin = state.nCurrentBin;
            target.milestoneArrest.assignment = state.nTrackedMilestone;
        }
        if (live && target.milestoneJoinedAt >= 0.0f && statistics && observedSeconds < target.milestoneJoinedAt)
        {
            // A live task reset cannot restart an attempt for free. Terminal
            // cleanup may reset the native clock; keep the last live snapshot then.
            target.milestoneJoinedAt = -2.0f;
            target.milestoneArrest.seconds = -1.0f;
        }
        if (target.milestoneJoinedAt >= 0.0f && statistics)
        {
            target.milestoneArrest.seconds = std::max(
                target.milestoneArrest.seconds,
                observedSeconds - target.milestoneJoinedAt
            );
            if (live)
            {
                target.milestoneArrest.heat = target.lastPursuitHeat;
                if (observedLosses >= 0)
                {
                    target.milestoneArrest.copsDestroyed = std::max(
                        target.milestoneArrest.copsDestroyed,
                        observedLosses
                    );
                }
            }
        }
        target.pursuitElapsedSeconds = std::isfinite(elapsedSeconds) && elapsedSeconds >= 0.0f ? elapsedSeconds : 0.0f;
        const float arrestProgress = g_pGame->pPursuit->GetPursuit(target.pursuit).GetArrestProgress();
        target.arrestProgress = std::isfinite(arrestProgress) && arrestProgress >= 0.0f ? arrestProgress : 0.0f;
        target.inSight = g_pGame->pPursuit->GetPursuit(target.pursuit).IsPerpInSight();
        target.canShowBusted = g_pGame->pPursuit->GetPursuit(target.pursuit).PursuitMeterCanShowBusted();
    }
}
} // namespace cpa::runtime
