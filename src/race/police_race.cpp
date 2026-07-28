#include "race/police_race.hpp"

#include "nfs/pursuit.hpp"

namespace cpa
{

CPoliceRace::CPoliceRace() = default;

void CPoliceRace::Reset()
{
    m_rules.Reset();
    m_runtime = {};
    ClearFinishedOpponents();
}

void CPoliceRace::ClearFinishedOpponents()
{
    // Clear the publication token first. Readers can never combine a new
    // event identity with an old opponent list.
    InterlockedExchangePointer(&m_pFinishedEvent, nullptr);
    for (auto& pOpponent : m_pFinishedOpponents)
    {
        pOpponent = nullptr;
    }
    m_nFinishedOpponentCount = 0;
    m_runtime.m_pSearchSuppressionLoggedPursuit = nullptr;
}

bool CPoliceRace::AddFinishedOpponent(void* pEvent, void* pRacer)
{
    if (!pEvent || !pRacer)
    {
        return false;
    }

    void* pPublishedEvent = InterlockedCompareExchangePointer(
        &m_pFinishedEvent, nullptr, nullptr);
    if (pPublishedEvent != pEvent)
    {
        ClearFinishedOpponents();
    }

    for (int i = 0; i < m_nFinishedOpponentCount; ++i)
    {
        if (m_pFinishedOpponents[i] == pRacer)
        {
            return false;
        }
    }
    if (m_nFinishedOpponentCount >= MAX_RACERS)
    {
        return false;
    }

    m_pFinishedOpponents[m_nFinishedOpponentCount++] = pRacer;
    InterlockedExchangePointer(&m_pFinishedEvent, pEvent);
    return true;
}

bool CPoliceRace::IsFinishedOpponent(void* pEvent, void* pRacer) const
{
    if (!pEvent || !pRacer ||
        InterlockedCompareExchangePointer(
            const_cast<void* volatile*>(&m_pFinishedEvent),
            nullptr, nullptr) != pEvent)
    {
        return false;
    }

    for (int i = 0; i < m_nFinishedOpponentCount; ++i)
    {
        if (m_pFinishedOpponents[i] == pRacer)
        {
            return true;
        }
    }
    return false;
}

int CPoliceRace::GetFinishedOpponentCount() const
{
    return m_nFinishedOpponentCount;
}

PoliceRacePursuitState CPoliceRace::ClassifyPursuit(
    void* pPursuit) const
{
    using nfs::CAIPursuit;
    using nfs::PursuitStatus;

    const CAIPursuit pursuit(pPursuit);
    if (!pursuit.IsValid())
    {
        return PoliceRacePursuitState::None;
    }
    const auto state = pursuit.GetStatus();
    if (pursuit.IsPerpBusted() ||
        state == PursuitStatus::Busted)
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

SPoliceRaceRuntime& CPoliceRace::GetRuntime()
{
    return m_runtime;
}

} // namespace cpa
