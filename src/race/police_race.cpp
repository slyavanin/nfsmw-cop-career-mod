#include "race/police_race.hpp"
#include "game/game.hpp"
#include "platform/sdk.hpp"

#include <NFSMODSDK/Game.MW05/Pursuit/Pursuit.h>

namespace cpa
{
CPoliceRace::CPoliceRace() = default;

void CPoliceRace::ResetInterval()
{
    Reset();
    m_start = {};
    m_boss = {};
    m_results.Reset();
    m_profileIdentity = 0;
}

void CPoliceRace::BeginInterval(
    std::uint32_t profileIdentity)
{
    ResetInterval();
    ++m_interval;
    m_profileIdentity = profileIdentity;
}

void CPoliceRace::Reset()
{
    m_rules.Reset();
    m_runtime = {};
    ClearFinishedOpponents();
}

void CPoliceRace::ClearFinishedOpponents()
{
    // Clear the publication token first. Readers can never combine a new
    // event identity with outcome records left by the previous race.
    m_pResolvedEvent.Exchange(nullptr);
    m_arrestedOpponents = {};
    m_finishedOpponents = {};
}

bool CPoliceRace::AddArrestedOpponent(native::GRaceParameters* pEvent, native::ISimable* pRacer)
{
    return pRacer && PublishEvent(pEvent) && !IsFinishedOpponent(pEvent, pRacer) && m_arrestedOpponents.Add(pRacer);
}

bool CPoliceRace::IsArrestedOpponent(native::GRaceParameters* pEvent, native::ISimable* pRacer) const
{
    return pEvent && pRacer && m_pResolvedEvent.Load() == pEvent && m_arrestedOpponents.Contains(pRacer);
}

int CPoliceRace::GetArrestedOpponentCount() const
{
    return m_arrestedOpponents.count;
}

native::ISimable* CPoliceRace::GetArrestedOpponent(int nIndex) const
{
    return m_arrestedOpponents.Get(nIndex);
}

bool CPoliceRace::AddFinishedOpponent(native::GRaceParameters* pEvent, native::ISimable* pRacer)
{
    return pRacer && PublishEvent(pEvent) && !IsArrestedOpponent(pEvent, pRacer) && m_finishedOpponents.Add(pRacer);
}

bool CPoliceRace::IsFinishedOpponent(native::GRaceParameters* pEvent, native::ISimable* pRacer) const
{
    return pEvent && pRacer && m_pResolvedEvent.Load() == pEvent && m_finishedOpponents.Contains(pRacer);
}

int CPoliceRace::GetFinishedOpponentCount() const
{
    return m_finishedOpponents.count;
}

native::ISimable* CPoliceRace::GetFinishedOpponent(int nIndex) const
{
    return m_finishedOpponents.Get(nIndex);
}

PoliceRacePursuitState CPoliceRace::ClassifyPursuit(native::IPursuit* pPursuit) const
{
    using nfs::IPursuit;
    using nfs::PursuitStatus;

    const auto pursuit = g_pGame->pPursuit->GetPursuit(pPursuit);
    if (!pursuit.IsValid())
    {
        return PoliceRacePursuitState::None;
    }
    const auto state = pursuit.GetPursuitStatus();
    if (pursuit.IsPerpBusted() || state == PursuitStatus::Busted)
    {
        return PoliceRacePursuitState::Busted;
    }
    if (state == PursuitStatus::Evaded)
    {
        return PoliceRacePursuitState::Evaded;
    }
    if (state == PursuitStatus::Cooldown)
    {
        return PoliceRacePursuitState::Cooldown;
    }
    return PoliceRacePursuitState::Active;
}

PoliceRaceController& CPoliceRace::GetRules()
{
    return m_rules;
}

const PoliceRaceController& CPoliceRace::GetRules() const
{
    return m_rules;
}

SPoliceRaceRuntime& CPoliceRace::GetRuntime()
{
    return m_runtime;
}

bool CPoliceRace::PublishEvent(native::GRaceParameters* pEvent)
{
    if (!pEvent)
    {
        return false;
    }

    native::GRaceParameters* pPublishedEvent = m_pResolvedEvent.Load();
    if (pPublishedEvent != pEvent)
    {
        ClearFinishedOpponents();
        m_pResolvedEvent.Exchange(pEvent);
    }
    return true;
}

bool CPoliceRace::ResolvedOpponents::Add(native::ISimable* racer)
{
    if (!racer || Contains(racer) || count >= MAX_RACERS)
    {
        return false;
    }
    racers[count++] = racer;
    return true;
}

bool CPoliceRace::ResolvedOpponents::Contains(native::ISimable* racer) const
{
    if (!racer)
    {
        return false;
    }
    for (int i = 0; i < count; ++i)
    {
        if (racers[i] == racer)
        {
            return true;
        }
    }
    return false;
}

native::ISimable* CPoliceRace::ResolvedOpponents::Get(int index) const
{
    return index >= 0 && index < count ? racers[index] : nullptr;
}
} // namespace cpa
