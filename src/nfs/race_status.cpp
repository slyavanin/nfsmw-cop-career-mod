#include "nfs/race_status.hpp"
#include "nfs/mw05/constants.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <limits>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/executable_profile.hpp"
#include "nfs/mw05/native.hpp"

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

GRacerInfoView::GRacerInfoView() = default;

GRacerInfoView::GRacerInfoView(void* pRaceStatus, int nIndex)
    : m_pRaceStatus(pRaceStatus)
    , m_nIndex(nIndex)
{
}

bool GRacerInfoView::IsValid() const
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

int GRacerInfoView::GetIndex() const
{
    return IsValid() ? m_nIndex : -1;
}

void* GRacerInfoView::GetSimable() const
{
    return IsValid() ? GetRacerSimable(m_nIndex) : nullptr;
}

bool GRacerInfoView::ReadFlag(std::size_t nOffset) const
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

bool GRacerInfoView::WriteFlag(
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

bool GRacerInfoView::IsKnockedOut() const
{
    return ReadFlag(game::layout::RacerKnockedOut);
}

bool GRacerInfoView::IsTotalled() const
{
    return ReadFlag(game::layout::RacerTotalled);
}

bool GRacerInfoView::IsEngineBlown() const
{
    return ReadFlag(game::layout::RacerEngineBlown);
}

bool GRacerInfoView::IsBusted() const
{
    return ReadFlag(game::layout::RacerBusted);
}

bool GRacerInfoView::IsChallengeComplete() const
{
    return ReadFlag(
        game::layout::RacerChallengeComplete);
}

bool GRacerInfoView::IsFinished() const
{
    return ReadFlag(game::layout::RacerFinished);
}

bool GRacerInfoView::DidNotFinish() const
{
    return ReadFlag(game::layout::RacerDidNotFinish);
}

bool GRacerInfoView::IsDisabled() const
{
    return IsKnockedOut() ||
        IsTotalled() ||
        IsEngineBlown();
}

bool GRacerInfoView::IsEliminated() const
{
    return IsDisabled() ||
        IsBusted() ||
        IsChallengeComplete() ||
        IsFinished() ||
        DidNotFinish();
}

bool GRacerInfoView::IsAvailablePursuitTarget() const
{
    return IsValid() &&
        GetSimable() != nullptr &&
        !IsEliminated();
}

bool GRacerInfoView::PublishBustedDidNotFinish() const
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

bool GRacerInfoView::PublishFinished() const
{
    return WriteFlag(game::layout::RacerFinished, true) &&
        WriteFlag(
            game::layout::RacerDidNotFinish, false);
}

bool GRacerInfoView::PublishDidNotFinish() const
{
    return WriteFlag(game::layout::RacerFinished, false) &&
        WriteFlag(
            game::layout::RacerDidNotFinish, true);
}

GRaceStatusView::GRaceStatusView() = default;

GRaceStatusView::GRaceStatusView(void* pNativeStatus)
    : m_pNativeStatus(pNativeStatus)
{
}

GRaceStatusView GRaceStatusView::Get()
{
    auto** ppStatus = reinterpret_cast<void**>(
        GameMemory::Rebase(
            game::address::global::RaceStatus));
    return GameMemory::IsReadable(ppStatus)
        ? GRaceStatusView(*ppStatus)
        : GRaceStatusView();
}

bool GRaceStatusView::IsValid() const
{
    return GameMemory::IsReadable(
        m_pNativeStatus,
        game::layout::RaceActivelyRacing + 1);
}

GRaceStatusView::NativeType* GRaceStatusView::GetNativeObject() const {
    return IsValid() ? static_cast<NativeType*>(m_pNativeStatus) : nullptr;
}

bool GRaceStatusView::IsLoading() const
{
    return IsValid() &&
        game::Field<const std::uint8_t>(
            m_pNativeStatus,
            game::layout::RaceIsLoading) != 0;
}

ERacePlayMode GRaceStatusView::GetPlayMode() const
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

bool GRaceStatusView::IsActivelyRacing() const
{
    return IsValid() &&
        game::Field<const std::uint8_t>(
            m_pNativeStatus,
            game::layout::RaceActivelyRacing) != 0;
}

bool GRaceStatusView::IsFreeroam() const
{
    return GetPlayMode() == eRPM_Freeroam;
}

bool GRaceStatusView::IsRacing() const
{
    return GetPlayMode() == eRPM_Racing &&
        IsActivelyRacing();
}

bool GRaceStatusView::IsRaceTimerRunning() const
{
    return IsRacing() &&
        game::Field<const std::uint8_t>(
            m_pNativeStatus,
            game::layout::RaceTimerRunning) != 0;
}

bool GRaceStatusView::IsDrivingSessionActive() const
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

bool GRaceStatusView::SetActivelyRacing(bool bActive) const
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

bool GRaceStatusView::PublishPoliceResult(void* pPlayer, bool bVictory) const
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
        game::Field<int>(record, game::layout::RacerPublishedRanking) =
            game::Field<int>(record, game::layout::RacerRankParticipant) ? rank : 0;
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

void* GRaceStatusView::GetParameters() const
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

int GRaceStatusView::GetRaceType() const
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

float GRaceStatusView::GetMaximumHeatLevel() const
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

std::uint32_t GRaceStatusView::GetCareerCashReward() const
{
    // Native winner path 0x611B84 requires context 2 (Career), calls
    // 0x5FB920 at 0x611BA5, truncates ST(0) through _ftol at 0x611BAA,
    // then credits UserProfile+0xB4. Quick Race and Challenge give no XP.
    void* parameters = GetParameters();
    const auto address = GameMemory::Rebase(game::address::function::GetRaceCashReward);
    const auto* code = reinterpret_cast<const std::uint8_t*>(address);
    if (!IsValid() || !GameMemory::IsReadable(parameters, game::layout::RaceParametersReadableSize) ||
        game::Field<const int>(m_pNativeStatus, game::layout::RaceContext) != game::race_context::Career ||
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

int GRaceStatusView::GetRacerCount() const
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

bool GRaceStatusView::ShowRaceOverMessage() const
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

bool GRaceStatusView::ShowWinningPostRaceScreen() const
{
    const auto address = GameMemory::Rebase(
        game::address::function::ShowWinningPostRaceScreen);
    const auto* code = reinterpret_cast<const std::uint8_t*>(address);
    if (!IsValid() || !GetParameters() ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(address)) ||
        !GameMemory::IsReadable(code,
            sizeof(profile::kExpectedShowWinningPostRaceScreen)) ||
        std::memcmp(code, profile::kExpectedShowWinningPostRaceScreen,
            sizeof(profile::kExpectedShowWinningPostRaceScreen)) != 0) return false;
    if (!SetActivelyRacing(false)) return false;
    using Function = void(CPA_CDECL*)();
    reinterpret_cast<Function>(address)();
    return true;
}

bool GRaceStatusView::ShowPostRaceResults() const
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

GRacerInfoView GRaceStatusView::GetRacer(int nIndex) const
{
    return nIndex >= 0 && nIndex < GetRacerCount()
        ? GRacerInfoView(m_pNativeStatus, nIndex)
        : GRacerInfoView();
}

GRacerInfoView GRaceStatusView::FindRacer(void* pSimable) const
{
    if (!pSimable)
    {
        return {};
    }
    for (int i = 0; i < GetRacerCount(); ++i)
    {
        GRacerInfoView racer = GetRacer(i);
        if (racer.GetSimable() == pSimable)
        {
            return racer;
        }
    }
    return {};
}

bool GRaceStatusView::ContainsRacer(void* pSimable) const
{
    return FindRacer(pSimable).IsValid();
}

} // namespace cpa::nfs
