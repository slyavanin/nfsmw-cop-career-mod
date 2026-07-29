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
    // event identity with outcome records left by the previous race.
    InterlockedExchangePointer(&m_pResolvedEvent, nullptr);
    for (auto& pOpponent : m_pArrestedOpponents)
    {
        pOpponent = nullptr;
    }
    m_nArrestedOpponentCount = 0;
    for (auto& pOpponent : m_pFinishedOpponents)
    {
        pOpponent = nullptr;
    }
    m_nFinishedOpponentCount = 0;
    m_runtime.m_pSearchSuppressionLoggedPursuit = nullptr;
}

bool CPoliceRace::PublishEvent(void* pEvent)
{
    if (!pEvent)
    {
        return false;
    }

    void* pPublishedEvent = InterlockedCompareExchangePointer(
        &m_pResolvedEvent, nullptr, nullptr);
    if (pPublishedEvent != pEvent)
    {
        ClearFinishedOpponents();
        InterlockedExchangePointer(&m_pResolvedEvent, pEvent);
    }
    return true;
}

bool CPoliceRace::ContainsResolvedOpponent(
    void* const* pOpponents,
    int nOpponentCount,
    void* pRacer) const
{
    if (!pRacer)
    {
        return false;
    }
    for (int i = 0; i < nOpponentCount; ++i)
    {
        if (pOpponents[i] == pRacer)
        {
            return true;
        }
    }
    return false;
}

bool CPoliceRace::AddArrestedOpponent(
    void* pEvent, void* pRacer)
{
    if (!pRacer || !PublishEvent(pEvent) ||
        ContainsResolvedOpponent(
            m_pArrestedOpponents,
            m_nArrestedOpponentCount,
            pRacer))
    {
        return false;
    }
    if (m_nArrestedOpponentCount >= MAX_RACERS)
    {
        return false;
    }

    m_pArrestedOpponents[m_nArrestedOpponentCount++] =
        pRacer;
    return true;
}

bool CPoliceRace::IsArrestedOpponent(
    void* pEvent, void* pRacer) const
{
    return pEvent && pRacer &&
        InterlockedCompareExchangePointer(
            const_cast<void* volatile*>(&m_pResolvedEvent),
            nullptr, nullptr) == pEvent &&
        ContainsResolvedOpponent(
            m_pArrestedOpponents,
            m_nArrestedOpponentCount,
            pRacer);
}

int CPoliceRace::GetArrestedOpponentCount() const
{
    return m_nArrestedOpponentCount;
}

void* CPoliceRace::GetArrestedOpponent(int nIndex) const
{
    return nIndex >= 0 &&
            nIndex < m_nArrestedOpponentCount
        ? m_pArrestedOpponents[nIndex]
        : nullptr;
}

bool CPoliceRace::AddFinishedOpponent(void* pEvent, void* pRacer)
{
    if (!pRacer || !PublishEvent(pEvent) ||
        IsArrestedOpponent(pEvent, pRacer))
    {
        return false;
    }
    if (ContainsResolvedOpponent(
            m_pFinishedOpponents,
            m_nFinishedOpponentCount,
            pRacer))
    {
        return false;
    }
    if (m_nFinishedOpponentCount >= MAX_RACERS)
    {
        return false;
    }

    m_pFinishedOpponents[m_nFinishedOpponentCount++] = pRacer;
    return true;
}

bool CPoliceRace::IsFinishedOpponent(void* pEvent, void* pRacer) const
{
    if (!pEvent || !pRacer ||
        InterlockedCompareExchangePointer(
            const_cast<void* volatile*>(&m_pResolvedEvent),
            nullptr, nullptr) != pEvent)
    {
        return false;
    }
    return ContainsResolvedOpponent(
        m_pFinishedOpponents,
        m_nFinishedOpponentCount,
        pRacer);
}

int CPoliceRace::GetFinishedOpponentCount() const
{
    return m_nFinishedOpponentCount;
}

void* CPoliceRace::GetFinishedOpponent(int nIndex) const
{
    return nIndex >= 0 &&
            nIndex < m_nFinishedOpponentCount
        ? m_pFinishedOpponents[nIndex]
        : nullptr;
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
