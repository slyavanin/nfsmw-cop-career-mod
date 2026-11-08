#include "platform/sdk.hpp"
#include "race/police_race_results.hpp"

#include <NFSMODSDK/Game.MW05/World/Activity.h>
#include <NFSMODSDK/Game.MW05/Career/CareerRaceDatabase.h>
#include <NFSMODSDK/Game.MW05/Race/RaceParameters.h>

#include <algorithm>
#include <array>

namespace cpa
{
bool PoliceRaceResults::Publish(const nfs::GRaceStatus& race, native::ISimable* simable, bool victory)
{
    const auto player = race.FindRacer(simable);
    if (!player.IsValid())
    {
        return false;
    }

    // Keep opponent order, but the player's result depends only on arrests.
    std::array<nfs::GRacerInfo, nfs::GRaceStatus::MaximumRacers> opponents{};
    int count = 0;
    for (int i = 0; i < race.GetRacerCount(); ++i)
    {
        const auto racer = race.GetRacer(i);
        if (!racer.IsValid())
        {
            return false;
        }
        if (i != player.GetIndex())
        {
            opponents[count++] = racer;
        }
    }
    std::stable_sort(
        opponents.begin(),
        opponents.begin() + count,
        [](const nfs::GRacerInfo& a, const nfs::GRacerInfo& b)
        {
            return a.GetRanking() < b.GetRanking();
        }
    );
    for (int i = 0; i < count; ++i)
    {
        if (!opponents[i].SetRanking(i + (victory ? 2 : 1)))
        {
            return false;
        }
    }
    if (!player.SetRanking(victory ? 1 : count + 1))
    {
        return false;
    }
    // Game.AllRacersDone (6051F0) accepts Finished and elimination flags,
    // but not DNF alone. Finish PlayerCar on either police outcome; its
    // explicit rank above carries victory/defeat, not track position.
    return player.PublishFinished();
}

bool PoliceRaceResults::EnsureCareerWin(const nfs::GRaceStatus& race, native::ISimable* player)
{
    if (race.GetContext() != nfs::RaceContext::Career || !race.GetParameters() || !race.FindRacer(player).IsFinished())
    {
        return false;
    }
    const auto database = nfs::CareerRaceDatabase::Get();
    const auto eventKey = nfs::GRaceParameters(race.GetParameters()).GetEventKey();
    if (!database.CanRecordRaceResult(eventKey))
    {
        return false;
    }
    if (database.HasWonRace(eventKey))
    {
        return true;
    }
    // The normal finish can skip RecordRaceResult. Restore our objective
    // outcome before its finished-human-winner lookup (5EB4E0), then use
    // the recorder called by 611CB4. Never replay the finish or its rewards.
    return Publish(race, player, true) && database.RecordCurrentRaceResult(eventKey, true) && database.HasWonRace(
               eventKey
           );
}

bool PoliceRaceResults::QueueBossVictory(
    const nfs::GRaceStatus& race,
    native::ISimable* player,
    std::uint32_t& queuedActivityKey
)
{
    queuedActivityKey = 0u;
    if (!race.IsValid() || race.IsLoading() || race.GetPlayMode() != nfs::eRPM_Racing || !race.GetBlacklistOpponentBin()
        || !race.FindRacer(player).IsFinished())
    {
        return false;
    }
    const nfs::GActivity activity(nfs::GRaceParameters(race.GetParameters()).GetActivityKey());
    constexpr int WinningPlace = 1;
    if (!activity.NotifyRacePlacement(player, WinningPlace))
    {
        return false;
    }
    queuedActivityKey = activity.GetKey();
    return true;
}
} // namespace cpa
