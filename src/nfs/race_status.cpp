#include "nfs/race_status.hpp"

#include <cstddef>
#include <cstdint>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs
{
namespace
{

constexpr int MAX_RACERS = 16;

using TGetGameElement = void*(CPA_CDECL*)(int);
using TGetRaceType = int(CPA_THISCALL*)(void*);
using TShowRaceOverSummary = void(CPA_CDECL*)();

void* GetRacerSimable(int nIndex)
{
    if (nIndex < 0 || nIndex >= MAX_RACERS)
    {
        return nullptr;
    }
    const auto getRacer = reinterpret_cast<TGetGameElement>(
        GameMemory::Rebase(
            game::address::function::GetRacerGameElement));
    return getRacer ? getRacer(nIndex + 1) : nullptr;
}

} // namespace

CRacerInfo::CRacerInfo() = default;

CRacerInfo::CRacerInfo(void* pRaceStatus, int nIndex)
    : m_pRaceStatus(pRaceStatus)
    , m_nIndex(nIndex)
{
}

bool CRacerInfo::IsValid() const
{
    if (m_nIndex < 0 || m_nIndex >= MAX_RACERS)
    {
        return false;
    }
    const auto* pInfo =
        static_cast<const std::uint8_t*>(m_pRaceStatus) +
        game::layout::RaceInfo +
        m_nIndex * game::layout::RaceInfoStride;
    return GameMemory::IsReadable(
        pInfo, game::layout::RaceInfoStride);
}

int CRacerInfo::GetIndex() const
{
    return IsValid() ? m_nIndex : -1;
}

void* CRacerInfo::GetSimable() const
{
    return IsValid() ? GetRacerSimable(m_nIndex) : nullptr;
}

bool CRacerInfo::ReadFlag(std::size_t nOffset) const
{
    if (!IsValid() ||
        nOffset >= game::layout::RaceInfoStride)
    {
        return false;
    }
    const auto* pInfo =
        static_cast<const std::uint8_t*>(m_pRaceStatus) +
        game::layout::RaceInfo +
        m_nIndex * game::layout::RaceInfoStride;
    return pInfo[nOffset] != 0;
}

bool CRacerInfo::IsKnockedOut() const
{
    return ReadFlag(game::layout::RacerKnockedOut);
}

bool CRacerInfo::IsTotalled() const
{
    return ReadFlag(game::layout::RacerTotalled);
}

bool CRacerInfo::IsEngineBlown() const
{
    return ReadFlag(game::layout::RacerEngineBlown);
}

bool CRacerInfo::IsBusted() const
{
    return ReadFlag(game::layout::RacerBusted);
}

bool CRacerInfo::IsChallengeComplete() const
{
    return ReadFlag(
        game::layout::RacerChallengeComplete);
}

bool CRacerInfo::IsFinished() const
{
    return ReadFlag(game::layout::RacerFinished);
}

bool CRacerInfo::DidNotFinish() const
{
    return ReadFlag(game::layout::RacerDidNotFinish);
}

bool CRacerInfo::IsDisabled() const
{
    return IsKnockedOut() ||
        IsTotalled() ||
        IsEngineBlown();
}

bool CRacerInfo::IsEliminated() const
{
    return IsDisabled() ||
        IsBusted() ||
        IsChallengeComplete() ||
        IsFinished() ||
        DidNotFinish();
}

bool CRacerInfo::IsAvailablePursuitTarget() const
{
    return IsValid() &&
        GetSimable() != nullptr &&
        !IsEliminated();
}

CRaceStatus::CRaceStatus() = default;

CRaceStatus::CRaceStatus(void* pNativeStatus)
    : m_pNativeStatus(pNativeStatus)
{
}

CRaceStatus CRaceStatus::Get()
{
    auto** ppStatus = reinterpret_cast<void**>(
        GameMemory::Rebase(
            game::address::global::RaceStatus));
    return GameMemory::IsReadable(ppStatus)
        ? CRaceStatus(*ppStatus)
        : CRaceStatus();
}

bool CRaceStatus::IsValid() const
{
    return GameMemory::IsReadable(
        m_pNativeStatus,
        game::layout::RaceActivelyRacing + 1);
}

void* CRaceStatus::GetNativeObject() const
{
    return IsValid() ? m_pNativeStatus : nullptr;
}

bool CRaceStatus::IsLoading() const
{
    return IsValid() &&
        game::Field<const std::uint8_t>(
            m_pNativeStatus,
            game::layout::RaceIsLoading) != 0;
}

ERacePlayMode CRaceStatus::GetPlayMode() const
{
    if (!IsValid())
    {
        return eRPM_Unknown;
    }
    const int mode = game::Field<const int>(
        m_pNativeStatus,
        game::layout::RacePlayMode);
    if (mode == eRPM_Freeroam ||
        mode == eRPM_Racing)
    {
        return static_cast<ERacePlayMode>(mode);
    }
    return eRPM_Unknown;
}

bool CRaceStatus::IsActivelyRacing() const
{
    return IsValid() &&
        game::Field<const std::uint8_t>(
            m_pNativeStatus,
            game::layout::RaceActivelyRacing) != 0;
}

bool CRaceStatus::IsFreeroam() const
{
    return GetPlayMode() == eRPM_Freeroam;
}

bool CRaceStatus::IsRacing() const
{
    return GetPlayMode() == eRPM_Racing &&
        IsActivelyRacing();
}

bool CRaceStatus::IsDrivingSessionActive() const
{
    if (!IsValid() || IsLoading())
    {
        return false;
    }
    if (IsFreeroam())
    {
        return GetRacerCount() == 0 &&
            GetParameters() == nullptr;
    }
    return IsRacing();
}

void* CRaceStatus::GetParameters() const
{
    if (!IsValid())
    {
        return nullptr;
    }
    void* pParameters = game::Field<void*>(
        m_pNativeStatus,
        game::layout::RaceParameters);
    return GameMemory::IsReadable(pParameters)
        ? pParameters
        : nullptr;
}

int CRaceStatus::GetRaceType() const
{
    void* pParameters = GetParameters();
    if (!pParameters)
    {
        return -1;
    }
    const auto getRaceType =
        reinterpret_cast<TGetRaceType>(
            GameMemory::Rebase(
                game::address::function::GetRaceType));
    return GameMemory::IsExecutableAddress(
               reinterpret_cast<void*>(getRaceType))
        ? getRaceType(pParameters)
        : -1;
}

int CRaceStatus::GetRacerCount() const
{
    if (!IsValid())
    {
        return 0;
    }
    int count = game::Field<const int>(
        m_pNativeStatus,
        game::layout::RaceCount);
    if (count < 0)
    {
        return 0;
    }
    return count > MAX_RACERS
        ? MAX_RACERS
        : count;
}

bool CRaceStatus::ShowRaceOverSummary() const
{
    // NotifyRaceFinished may clear mActivelyRacing before returning. The
    // stock script still raises the summary event afterwards, so validity of
    // the singleton—not the transient racing flag—is the correct guard.
    if (!IsValid())
    {
        return false;
    }

    const auto showSummary =
        reinterpret_cast<TShowRaceOverSummary>(
            GameMemory::Rebase(
                game::address::function::ShowRaceOverSummary));
    if (!GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(showSummary)))
    {
        return false;
    }

    showSummary();
    return true;
}

CRacerInfo CRaceStatus::GetRacer(int nIndex) const
{
    return nIndex >= 0 && nIndex < GetRacerCount()
        ? CRacerInfo(m_pNativeStatus, nIndex)
        : CRacerInfo();
}

CRacerInfo CRaceStatus::FindRacer(void* pSimable) const
{
    if (!pSimable)
    {
        return {};
    }
    for (int i = 0; i < GetRacerCount(); ++i)
    {
        CRacerInfo racer = GetRacer(i);
        if (racer.GetSimable() == pSimable)
        {
            return racer;
        }
    }
    return {};
}

bool CRaceStatus::ContainsRacer(void* pSimable) const
{
    return FindRacer(pSimable).IsValid();
}

} // namespace cpa::nfs
