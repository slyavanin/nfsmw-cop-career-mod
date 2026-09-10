#include "nfs/race_status.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <limits>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/executable_profile.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs
{
namespace
{

constexpr int MAX_RACERS = 16;

using TGetGameElement = void*(CPA_CDECL*)(int);
using TGetRaceType = int(CPA_THISCALL*)(void*);
using TGetMaximumHeatLevel =
    float(CPA_THISCALL*)(void*);
using TShowRaceOverMessage = void(CPA_CDECL*)();
using TAllocateEvent = void*(CPA_CDECL*)(std::size_t);
using TConstructShowResultsEvent =
    void*(CPA_THISCALL*)(void*, int, bool);
using TSetActivelyRacing =
    void(CPA_THISCALL*)(void*, bool);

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

bool CRacerInfo::WriteFlag(
    std::size_t nOffset, bool bValue) const
{
    if (!IsValid() ||
        nOffset >= game::layout::RaceInfoStride)
    {
        return false;
    }
    auto* pInfo =
        static_cast<std::uint8_t*>(m_pRaceStatus) +
        game::layout::RaceInfo +
        m_nIndex * game::layout::RaceInfoStride;
    pInfo[nOffset] = bValue ? 1u : 0u;
    return true;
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

bool CRacerInfo::PublishBustedDidNotFinish() const
{
    // CommitRacerBust owns the vehicle/AI transition. GRaceStatus keeps a
    // separate result record which must be updated for the post-race script,
    // but calling Game_NotifyRaceFinished with the arrested Simable re-enters
    // finish-line code that assumes a live racer and corrupts its async UI
    // work item. Publish only the two result flags consumed by standings.
    return WriteFlag(game::layout::RacerBusted, true) &&
        WriteFlag(
            game::layout::RacerDidNotFinish, true);
}

bool CRacerInfo::PublishFinished() const
{
    return WriteFlag(game::layout::RacerFinished, true) &&
        WriteFlag(
            game::layout::RacerDidNotFinish, false);
}

bool CRacerInfo::PublishDidNotFinish() const
{
    return WriteFlag(game::layout::RacerFinished, false) &&
        WriteFlag(
            game::layout::RacerDidNotFinish, true);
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

bool CRaceStatus::IsRaceTimerRunning() const
{
    return IsRacing() &&
        game::Field<const std::uint8_t>(
            m_pNativeStatus,
            game::layout::RaceTimerRunning) != 0;
}

bool CRaceStatus::IsDrivingSessionActive() const
{
    if (!IsValid() || IsLoading())
    {
        return false;
    }
    if (IsFreeroam())
    {
        // GRaceStatus keeps the previous event parameters and racer roster
        // alive while the post-race frontend consumes its standings. Those
        // stale fields are not proof that Free Roam is inactive and previously
        // prevented a COP* PlayerCar from being rebound after leaving a race.
        // The loading flag and native play mode are the authoritative world
        // lifetime signals here.
        return true;
    }
    return IsRacing();
}

bool CRaceStatus::SetActivelyRacing(bool bActive) const
{
    const auto address = GameMemory::Rebase(
        game::address::function::
            RaceStatusSetActivelyRacing);
    const auto* code =
        reinterpret_cast<const std::uint8_t*>(address);
    if (!IsValid() ||
        !GameMemory::IsReadable(
            code,
            sizeof(profile::
                kExpectedRaceStatusSetActivelyRacingPrologue)) ||
        std::memcmp(
            code,
            profile::
                kExpectedRaceStatusSetActivelyRacingPrologue,
            sizeof(profile::
                kExpectedRaceStatusSetActivelyRacingPrologue)) != 0)
    {
        return false;
    }
    reinterpret_cast<TSetActivelyRacing>(address)(
        m_pNativeStatus, bActive);
    return IsActivelyRacing() == bActive;
}

bool CRaceStatus::PublishPoliceResult(void* pPlayer, bool bVictory) const
{
    const auto player = FindRacer(pPlayer);
    if (!player.IsValid()) return false;

    // Keep opponent order, but the player's result depends only on arrests.
    // Both native ranking columns are consumed by the post-race frontend.
    std::array<int, MAX_RACERS> opponents{};
    int count = 0;
    auto info = [this](int index) {
        return static_cast<std::uint8_t*>(m_pNativeStatus) +
            game::layout::RaceInfo + index * game::layout::RaceInfoStride;
    };
    for (int i = 0; i < GetRacerCount(); ++i)
    {
        if (!GetRacer(i).IsValid()) return false;
        if (i != player.GetIndex()) opponents[count++] = i;
    }
    std::stable_sort(opponents.begin(), opponents.begin() + count,
        [&](int a, int b) {
            return game::Field<int>(info(a), game::layout::RacerRanking) <
                game::Field<int>(info(b), game::layout::RacerRanking);
        });
    auto publishRank = [&](int index, int rank) {
        auto* record = info(index);
        game::Field<int>(record, game::layout::RacerRanking) = rank;
        // UpdateRanks writes +0x14 only for a ranked participant (+0x04).
        game::Field<int>(record, game::layout::RacerRanking + 4) =
            game::Field<int>(record, 4) ? rank : 0;
    };
    for (int i = 0; i < count; ++i)
        publishRank(opponents[i], i + (bVictory ? 2 : 1));
    publishRank(player.GetIndex(), bVictory ? 1 : count + 1);
    // Game.AllRacersDone (6051F0h, registered at 61ECCEh) accepts Finished
    // and the knockout/totalled/engine-blown/busted flags, but never DNF at
    // +190h. A DNF-only PlayerCar leaves the race script running behind the
    // results screen. Finish its participation on either police outcome;
    // the explicit rank above carries victory/defeat, not track position.
    return player.PublishFinished();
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

float CRaceStatus::GetMaximumHeatLevel() const
{
    void* pParameters = GetParameters();
    const auto address = GameMemory::Rebase(
        game::address::function::
            GetRaceMaximumHeatLevel);
    const auto* code =
        reinterpret_cast<const std::uint8_t*>(
            address);
    if (!IsRacing() ||
        !pParameters ||
        !GameMemory::IsReadable(
            code,
            sizeof(profile::
                kExpectedGetRaceMaximumHeatLevelPrologue)) ||
        std::memcmp(
            code,
            profile::
                kExpectedGetRaceMaximumHeatLevelPrologue,
            sizeof(profile::
                kExpectedGetRaceMaximumHeatLevelPrologue)) != 0)
    {
        return 0.0f;
    }

    const float maximum =
        reinterpret_cast<TGetMaximumHeatLevel>(
            address)(pParameters);
    return maximum >= 1.0f
        ? maximum
        : 0.0f;
}

std::uint32_t CRaceStatus::GetCareerCashReward() const
{
    // Native winner path 0x611B84 requires context 2 (Career), calls
    // 0x5FB920 at 0x611BA5, truncates ST(0) through _ftol at 0x611BAA,
    // then credits UserProfile+0xB4. Quick Race and Challenge give no XP.
    void* parameters = GetParameters();
    const auto address = GameMemory::Rebase(game::address::function::GetRaceCashReward);
    const auto* code = reinterpret_cast<const std::uint8_t*>(address);
    if (!IsValid() || !GameMemory::IsReadable(parameters, 0x14u) ||
        game::Field<const int>(m_pNativeStatus, game::layout::RaceContext) != 2 ||
        !GameMemory::IsReadable(code, sizeof(profile::kExpectedGetRaceCashRewardPrologue)) ||
        std::memcmp(code, profile::kExpectedGetRaceCashRewardPrologue,
            sizeof(profile::kExpectedGetRaceCashRewardPrologue)) != 0)
        return 0u;
    using GetReward = float(CPA_THISCALL*)(void*);
    const float reward = reinterpret_cast<GetReward>(address)(parameters);
    if (!std::isfinite(reward) || reward <= 0.0f) return 0u;
    const auto maximum = std::numeric_limits<std::uint32_t>::max();
    return static_cast<double>(reward) >= maximum ? maximum :
        static_cast<std::uint32_t>(reward);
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

bool CRaceStatus::ShowRaceOverMessage() const
{
    // NotifyRaceFinished may clear mActivelyRacing before returning. The
    // stock script still raises the race-over message afterwards, so validity
    // of the singleton—not the transient racing flag—is the correct guard.
    if (!IsValid())
    {
        return false;
    }

    const auto showMessage =
        reinterpret_cast<TShowRaceOverMessage>(
            GameMemory::Rebase(
                game::address::function::ShowRaceOverMessage));
    if (!GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(showMessage)))
    {
        return false;
    }

    showMessage();
    return true;
}

bool CRaceStatus::ShowPostRaceResults() const
{
    // EShowRaceOverMessage and EShowResults are distinct native events. The
    // former displays the position banner; the latter synchronously opens
    // PostRace_Results.fng. Police objectives do not pass through the stock
    // HUD action that normally constructs EShowResults, so reproduce that
    // final event explicitly.
    const auto allocateAddress = GameMemory::Rebase(
        game::address::function::AllocateEvent);
    const auto constructAddress = GameMemory::Rebase(
        game::address::function::
            ConstructShowResultsEvent);
    const auto* allocateCode =
        reinterpret_cast<const std::uint8_t*>(
            allocateAddress);
    const auto* constructCode =
        reinterpret_cast<const std::uint8_t*>(
            constructAddress);
    if (!IsValid() ||
        !GameMemory::IsReadable(
            allocateCode,
            sizeof(profile::
                kExpectedAllocateEventPrologue)) ||
        std::memcmp(
            allocateCode,
            profile::kExpectedAllocateEventPrologue,
            sizeof(profile::
                kExpectedAllocateEventPrologue)) != 0 ||
        !GameMemory::IsReadable(
            constructCode,
            sizeof(profile::
                kExpectedConstructShowResultsEventPrologue)) ||
        std::memcmp(
            constructCode,
            profile::
                kExpectedConstructShowResultsEventPrologue,
            sizeof(profile::
                kExpectedConstructShowResultsEventPrologue)) != 0)
    {
        return false;
    }

    constexpr std::size_t SHOW_RESULTS_EVENT_SIZE = 0x10u;
    constexpr int POST_RACE_RESULTS = 0;
    // The stock constructor's second argument suppresses the transition when
    // the ordinary frontend gate is closed. That gate is already closed by
    // SetActivelyRacing(false) in the police finish path, so false selects
    // the constructor's native forced-transition branch.
    constexpr bool RESPECT_FRONTEND_GATE = false;

    void* pEvent =
        reinterpret_cast<TAllocateEvent>(allocateAddress)(
            SHOW_RESULTS_EVENT_SIZE);
    if (!GameMemory::IsReadable(
            pEvent, SHOW_RESULTS_EVENT_SIZE))
    {
        return false;
    }

    reinterpret_cast<TConstructShowResultsEvent>(
        constructAddress)(
            pEvent,
            POST_RACE_RESULTS,
            RESPECT_FRONTEND_GATE);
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
