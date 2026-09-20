#include "nfs/race_status.hpp"
#include "nfs/mw05/career_race.hpp"
#include "nfs/mw05/types.hpp"
#include "nfs/activity.hpp"
#include "nfs/mw05/constants.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/executable_profile.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::nfs
{
using CareerRace = game::mw05::CareerRace;
namespace
{
constexpr int MAX_RACERS = 16;

using TGetGameElement = native::ISimable*(CPA_CDECL*)(int);
using TShowRaceOverMessage = void(CPA_CDECL*)();
using TAllocateEvent = void*(CPA_CDECL*)(std::size_t);
using TConstructShowResultsEvent = void*(CPA_THISCALL*)(void*, int, bool);
using TSetActivelyRacing = void(CPA_THISCALL*)(native::GRaceStatus*, bool);

native::ISimable* GetRacerSimable(int nIndex)
{
    if (nIndex < 0 || nIndex >= MAX_RACERS)
    {
        return nullptr;
    }
    const auto getRacer = reinterpret_cast<TGetGameElement>(GameMemory::Rebase(
        game::address::function::GetRacerGameElement
    ));
    return getRacer ? getRacer(nIndex + 1) : nullptr;
}
} // namespace

GRacerInfoView::GRacerInfoView() = default;

GRacerInfoView::GRacerInfoView(native::GRaceStatus* pRaceStatus, int nIndex) :
    m_pRaceStatus(pRaceStatus),
    m_nIndex(nIndex)
{
}

bool GRacerInfoView::IsValid() const
{
    if (m_nIndex < 0 || m_nIndex >= MAX_RACERS)
    {
        return false;
    }
    const auto* pInfo = reinterpret_cast<const std::uint8_t*>(m_pRaceStatus) + game::layout::RaceInfo + m_nIndex *
                        game::layout::RaceInfoStride;
    return GameMemory::IsReadable(pInfo, game::layout::RaceInfoStride);
}

int GRacerInfoView::GetIndex() const
{
    return IsValid() ? m_nIndex : -1;
}

NFSPluginSDK::MW05::ISimable* GRacerInfoView::GetSimable() const
{
    return IsValid() ? GetRacerSimable(m_nIndex) : nullptr;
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
    return ReadFlag(game::layout::RacerChallengeComplete);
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
    return IsKnockedOut() || IsTotalled() || IsEngineBlown();
}

bool GRacerInfoView::IsEliminated() const
{
    return IsDisabled() || IsBusted() || IsChallengeComplete() || IsFinished() || DidNotFinish();
}

bool GRacerInfoView::IsAvailablePursuitTarget() const
{
    return IsValid() && GetSimable() != nullptr && !IsEliminated();
}

bool GRacerInfoView::PublishBustedDidNotFinish() const
{
    // CommitRacerBust owns the vehicle/AI transition. GRaceStatus keeps a
    // separate result record which must be updated for the post-race script,
    // but calling Game_NotifyRaceFinished with the arrested Simable re-enters
    // finish-line code that assumes a live racer and corrupts its async UI
    // work item. Publish only the two result flags consumed by standings.
    return WriteFlag(game::layout::RacerBusted, true) && WriteFlag(game::layout::RacerDidNotFinish, true);
}

bool GRacerInfoView::PublishFinished() const
{
    return WriteFlag(game::layout::RacerFinished, true) && WriteFlag(game::layout::RacerDidNotFinish, false);
}

bool GRacerInfoView::PublishDidNotFinish() const
{
    return WriteFlag(game::layout::RacerFinished, false) && WriteFlag(game::layout::RacerDidNotFinish, true);
}

bool GRacerInfoView::ReadFlag(std::size_t nOffset) const
{
    if (!IsValid() || nOffset >= game::layout::RaceInfoStride)
    {
        return false;
    }
    const auto* pInfo = reinterpret_cast<const std::uint8_t*>(m_pRaceStatus) + game::layout::RaceInfo + m_nIndex *
                        game::layout::RaceInfoStride;
    return pInfo[nOffset] != 0;
}

bool GRacerInfoView::WriteFlag(std::size_t nOffset, bool bValue) const
{
    if (!IsValid() || nOffset >= game::layout::RaceInfoStride)
    {
        return false;
    }
    auto* pInfo = reinterpret_cast<std::uint8_t*>(m_pRaceStatus) + game::layout::RaceInfo + m_nIndex *
                  game::layout::RaceInfoStride;
    pInfo[nOffset] = bValue ? 1u : 0u;
    return true;
}

GRaceStatusView::GRaceStatusView() = default;

GRaceStatusView::GRaceStatusView(NativeType* pNativeStatus) :
    m_pNativeStatus(pNativeStatus)
{
}

GRaceStatusView GRaceStatusView::Get()
{
    auto** ppStatus = reinterpret_cast<native::GRaceStatus**>(GameMemory::Rebase(game::address::global::RaceStatus));
    return GameMemory::IsReadable(ppStatus) ? GRaceStatusView(*ppStatus) : GRaceStatusView();
}

bool GRaceStatusView::IsValid() const
{
    return GameMemory::IsReadable(m_pNativeStatus, game::layout::RaceActivelyRacing + 1);
}

GRaceStatusView::NativeType* GRaceStatusView::GetNativeObject() const
{
    return IsValid() ? m_pNativeStatus : nullptr;
}

bool GRaceStatusView::IsLoading() const
{
    return IsValid() && game::Field<const std::uint8_t>(m_pNativeStatus, game::layout::RaceIsLoading) != 0;
}

ERacePlayMode GRaceStatusView::GetPlayMode() const
{
    if (!IsValid())
    {
        return eRPM_Unknown;
    }
    const int mode = game::Field<const int>(m_pNativeStatus, game::layout::RacePlayMode);
    if (mode == eRPM_Freeroam || mode == eRPM_Racing)
    {
        return static_cast<ERacePlayMode>(mode);
    }
    return eRPM_Unknown;
}

RaceContext GRaceStatusView::GetContext() const
{
    // 7AB50B passes 0 to GRaceDatabase::SetRace (600AB0); 5F9EB1..5F9EBD
    // copies its context into GRaceStatus. Career is assigned 2 at 5FE469.
    if (!IsValid())
    {
        return RaceContext::Unknown;
    }
    const auto context = game::Field<int>(m_pNativeStatus, game::layout::RaceContext);
    return context >= 0 && context <= 2 ? static_cast<RaceContext>(context) : RaceContext::Unknown;
}

bool GRaceStatusView::IsActivelyRacing() const
{
    return IsValid() && game::Field<const std::uint8_t>(m_pNativeStatus, game::layout::RaceActivelyRacing) != 0;
}

bool GRaceStatusView::IsFreeroam() const
{
    return GetPlayMode() == eRPM_Freeroam;
}

bool GRaceStatusView::IsRacing() const
{
    return GetPlayMode() == eRPM_Racing && IsActivelyRacing();
}

bool GRaceStatusView::IsRaceTimerRunning() const
{
    return IsRacing() && game::Field<const std::uint8_t>(m_pNativeStatus, game::layout::RaceTimerRunning) != 0;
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
    const auto address = GameMemory::Rebase(game::address::function::RaceStatusSetActivelyRacing);
    const auto* code = reinterpret_cast<const std::uint8_t*>(address);
    if (!IsValid() || !GameMemory::IsReadable(code, sizeof(profile::kExpectedRaceStatusSetActivelyRacingPrologue)) ||
        std::memcmp(
            code,
            profile::kExpectedRaceStatusSetActivelyRacingPrologue,
            sizeof(profile::kExpectedRaceStatusSetActivelyRacingPrologue)
        ) != 0)
    {
        return false;
    }
    reinterpret_cast<TSetActivelyRacing>(address)(m_pNativeStatus, bActive);
    return IsActivelyRacing() == bActive;
}

bool GRaceStatusView::PublishPoliceResult(native::ISimable* pPlayer, bool bVictory) const
{
    const auto player = FindRacer(pPlayer);
    if (!player.IsValid())
    {
        return false;
    }

    // Keep opponent order, but the player's result depends only on arrests.
    // Both native ranking columns are consumed by the post-race frontend.
    std::array<int, MAX_RACERS> opponents{};
    int count = 0;
    auto info = [this](int index)
    {
        return reinterpret_cast<std::uint8_t*>(m_pNativeStatus) + game::layout::RaceInfo + index *
               game::layout::RaceInfoStride;
    };
    for (int i = 0; i < GetRacerCount(); ++i)
    {
        if (!GetRacer(i).IsValid())
        {
            return false;
        }
        if (i != player.GetIndex())
        {
            opponents[count++] = i;
        }
    }
    std::stable_sort(
        opponents.begin(),
        opponents.begin() + count,
        [&](int a, int b)
        {
            return game::Field<int>(info(a), game::layout::RacerRanking) < game::Field<int>(
                       info(b),
                       game::layout::RacerRanking
                   );
        }
    );
    auto publishRank = [&](int index, int rank)
    {
        auto* record = info(index);
        game::Field<int>(record, game::layout::RacerRanking) = rank;
        // UpdateRanks writes +0x14 only for a ranked participant (+0x04).
        game::Field<int>(record, game::layout::RacerPublishedRanking) = game::Field<int>(
                                                                            record,
                                                                            game::layout::RacerRankParticipant
                                                                        )
                                                                            ? rank
                                                                            : 0;
    };
    for (int i = 0; i < count; ++i)
    {
        publishRank(opponents[i], i + (bVictory ? 2 : 1));
    }
    publishRank(player.GetIndex(), bVictory ? 1 : count + 1);
    // Game.AllRacersDone (6051F0h, registered at 61ECCEh) accepts Finished
    // and the knockout/totalled/engine-blown/busted flags, but never DNF at
    // +190h. A DNF-only PlayerCar leaves the race script running behind the
    // results screen. Finish its participation on either police outcome;
    // the explicit rank above carries victory/defeat, not track position.
    return player.PublishFinished();
}

bool GRaceStatusView::EnsureCareerRaceWin(native::ISimable* player) const
{
    if (GetContext() != RaceContext::Career || !GetParameters() || !FindRacer(player).IsFinished())
    {
        return false;
    }

    const auto matches = [](std::uintptr_t address, const std::uint8_t* bytes, std::size_t size)
    {
        const auto* code = reinterpret_cast<const void*>(GameMemory::Rebase(address));
        return GameMemory::IsExecutableAddress(code) && GameMemory::IsReadable(code, size) && std::memcmp(
                   code,
                   bytes,
                   size
               ) == 0;
    };
    auto** slot = reinterpret_cast<void**>(GameMemory::Rebase(CareerRace::Database));
    if (
    !matches(CareerRace::EventHash, CareerRace::EventHashSignature, sizeof(CareerRace::EventHashSignature)) ||
    !matches(CareerRace::RecordResult, CareerRace::RecordResultSignature, sizeof(CareerRace::RecordResultSignature)) ||
    !GameMemory::IsReadable(slot) || !GameMemory::IsReadable(*slot, CareerRace::DatabaseExtent))
    {
        return false;
    }
    void* database = *slot;
    const auto count = game::Field<std::uint32_t>(database, CareerRace::RecordCount);
    auto* records = game::Field<std::uint8_t*>(database, CareerRace::Records);
    if (
    !count || count > CareerRace::MaximumRecords || !GameMemory::IsReadable(records, count * CareerRace::RecordSize))
    {
        return false;
    }
    const auto hash =
    reinterpret_cast<std::uint32_t(CPA_THISCALL*)(void*)>(GameMemory::Rebase(CareerRace::EventHash))(GetParameters());
    if (!hash)
    {
        return false;
    }
    bool hasRecordSlot = false;
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const auto key = game::Field<std::uint32_t>(records + i * CareerRace::RecordSize, CareerRace::RecordKey);
        if (!key || key == hash)
        {
            hasRecordSlot = true;
            break;
        }
    }
    if (!hasRecordSlot)
    {
        return false;
    }
    // Read without the native query's create-on-miss side effect (5DCA93).
    const auto won = [&]()
    {
        for (std::uint32_t i = 0; i < count; ++i)
        {
            const auto* record = records + i * CareerRace::RecordSize;
            const auto key = game::Field<std::uint32_t>(record, CareerRace::RecordKey);
            if (key == hash)
            {
                return (game::Field<std::uint32_t>(record, CareerRace::RecordFlags) & CareerRace::WonFlag) != 0;
            }
            if (!key)
            {
                break;
            }
        }
        return false;
    };
    if (won())
    {
        return true;
    }
    // The normal finish path can skip RecordRaceResult. Re-establish the
    // police objective outcome before its finished-human-winner lookup
    // (5EB4E0), then use the same recorder as 611CB4. No rewards are replayed.
    if (!PublishPoliceResult(player, true))
    {
        return false;
    }
    reinterpret_cast<void(CPA_THISCALL*)(void*, bool)>(GameMemory::Rebase(CareerRace::RecordResult))(database, true);
    return won();
}

native::GRaceParameters* GRaceStatusView::GetParameters() const
{
    if (!IsValid())
    {
        return nullptr;
    }
    native::GRaceParameters* pParameters = game::Field<native::GRaceParameters*>(
        m_pNativeStatus,
        game::layout::RaceParameters
    );
    return GameMemory::IsReadable(pParameters) ? pParameters : nullptr;
}

int GRaceStatusView::GetRaceType() const
{
    return GRaceParametersView(GetParameters()).GetRaceType();
}

int GRaceStatusView::GetBlacklistOpponentBin() const
{
    native::GRaceParameters* parameters = GetParameters();
    if (!IsValid() || game::Field<int>(m_pNativeStatus, game::layout::RaceContext) != game::race_context::Career || !
        GameMemory::IsReadable(parameters, game::layout::RaceParametersReadableSize))
    {
        return 0;
    }
    // The rival PhotoFinish and leaderboard both use this compact-record bit:
    // 5FBD90..5FBDA3, called at 58E69A and 600752. Never infer a boss from
    // opponent count, vehicle model, or the player's current career bin.
    // Frontend-launched races are clones with mIndex == nullptr (602680).
    // Use the native attribute fallback too; a compact-index-only check
    // would accidentally send precisely those duels to ordinary standings.

    const auto* rivalCode = reinterpret_cast<const void*>(GameMemory::Rebase(CareerRace::IsRivalRace));
    void* index = game::Field<void*>(parameters, CareerRace::ParametersIndex);
    if (
    (index && !GameMemory::IsReadable(index, CareerRace::IndexExtent)) ||
    (!index && !GameMemory::IsReadable(game::Field<void*>(parameters, CareerRace::ParametersAttributes), CareerRace::AttributesExtent)) ||
    !GameMemory::IsExecutableAddress(rivalCode) ||
    !GameMemory::IsReadable(rivalCode, sizeof(CareerRace::IsRivalRaceSignature)) ||
    std::memcmp(rivalCode, CareerRace::IsRivalRaceSignature, sizeof(CareerRace::IsRivalRaceSignature)))
    {
        return 0;
    }
    if (!reinterpret_cast<bool(CPA_THISCALL*)(void*)>(GameMemory::Rebase(CareerRace::IsRivalRace))(parameters))
    {
        return 0;
    }

    const auto* code = reinterpret_cast<const void*>(GameMemory::Rebase(CareerRace::BinNumber));
    if (
    !GameMemory::IsExecutableAddress(code) || !GameMemory::IsReadable(code, sizeof(CareerRace::BinNumberSignature)) ||
    std::memcmp(code, CareerRace::BinNumberSignature, sizeof(CareerRace::BinNumberSignature)))
    {
        return 0;
    }
    // Status+196C follows the RACER profile, even when another police case
    // was selected. Match the event's parent vault instead, as the native
    // cross-bin check does at 5FDCEF..5FDCF3 (params+0C == bin+14).
    auto* slot = reinterpret_cast<void**>(GameMemory::Rebase(CareerRace::Database));
    if (!GameMemory::IsReadable(slot) || !GameMemory::IsReadable(*slot, CareerRace::DatabaseBinsExtent))
    {
        return 0;
    }
    const auto count = game::Field<std::uint32_t>(*slot, CareerRace::BinCount);
    auto* bins = game::Field<std::uint8_t*>(*slot, CareerRace::Bins);
    void* parent = game::Field<void*>(parameters, CareerRace::ParametersParent);
    if (
    !parent || !count || count > CareerRace::MaximumBins || !GameMemory::IsReadable(bins, count * CareerRace::BinSize))
    {
        return 0;
    }
    for (std::uint32_t i = 0; i < count; ++i)
    {
        void* bin = bins + i * CareerRace::BinSize;
        if (game::Field<void*>(bin, CareerRace::BinParent) == parent)
        {
            const int number =
            reinterpret_cast<int(CPA_THISCALL*)(void*)>(GameMemory::Rebase(CareerRace::BinNumber))(bin);
            return number >= static_cast<int>(CareerRace::FirstBlacklistBin) &&
                   number <= static_cast<int>(CareerRace::LastBlacklistBin)
                   ? number
                   : 0;
        }
    }
    return 0;
}

bool GRaceStatusView::IsFinalBossRace() const
{
    if (!GetBlacklistOpponentBin()) return false;
    auto* parameters = GetParameters();
    const auto* record = game::Field<const std::uint8_t*>(parameters, CareerRace::ParametersIndex);
    if (!GameMemory::IsReadable(record, CareerRace::EventRecordExtent))
        return false;

    // The native rival list is read at 60325E/603277. Its entries resolve
    // to career event keys (601020 -> 5FAB40), not activity keys.

    const auto* countCode = reinterpret_cast<const void*>(GameMemory::Rebase(CareerRace::RivalRaceCount));
    const auto* keyCode = reinterpret_cast<const void*>(GameMemory::Rebase(CareerRace::RivalRaceKey));
    if (
    !GameMemory::IsExecutableAddress(countCode) || !GameMemory::IsExecutableAddress(keyCode) ||
    !GameMemory::IsReadable(countCode, sizeof(CareerRace::RivalRaceCountSignature)) ||
    !GameMemory::IsReadable(keyCode, sizeof(CareerRace::RivalRaceKeySignature)) ||
    std::memcmp(countCode, CareerRace::RivalRaceCountSignature, sizeof(CareerRace::RivalRaceCountSignature)) ||
    std::memcmp(keyCode, CareerRace::RivalRaceKeySignature, sizeof(CareerRace::RivalRaceKeySignature)))
        return false;

    auto* slot = reinterpret_cast<void**>(GameMemory::Rebase(CareerRace::Database));
    if (!GameMemory::IsReadable(slot) || !GameMemory::IsReadable(*slot, CareerRace::DatabaseBinsExtent))
        return false;
    const auto count = game::Field<std::uint32_t>(*slot, CareerRace::BinCount);
    auto* bins = game::Field<std::uint8_t*>(*slot, CareerRace::Bins);
    if (!count || count > CareerRace::MaximumBins || !GameMemory::IsReadable(bins, count * CareerRace::BinSize))
        return false;
    for (std::uint32_t i = 0; i < count; ++i)
    {
        void* bin = bins + i * CareerRace::BinSize;
        if (
        game::Field<void*>(bin, CareerRace::BinParent) != game::Field<void*>(parameters, CareerRace::ParametersParent))
            continue;
        const auto races =
        reinterpret_cast<unsigned(CPA_THISCALL*)(void*)>(GameMemory::Rebase(CareerRace::RivalRaceCount))(bin);
        if (!races || races > CareerRace::MaximumRivalRaces)
            return false;
        const auto lastKey = reinterpret_cast<std::uint32_t(CPA_THISCALL*)(void*, unsigned)>(
        GameMemory::Rebase(CareerRace::RivalRaceKey))(bin, races - 1u);
        return lastKey && lastKey == game::Field<std::uint32_t>(record, CareerRace::EventRecordKey);
    }
    return false;
}

bool GRaceStatusView::CanLeavePoliceOperation() const
{

    const auto matches = [](std::uintptr_t address, const std::uint8_t* bytes, std::size_t size)
    {
        const auto* code = reinterpret_cast<const void*>(GameMemory::Rebase(address));
        return GameMemory::IsExecutableAddress(code) && GameMemory::IsReadable(code, size) && std::memcmp(
                   code,
                   bytes,
                   size
               ) == 0;
    };
    return IsValid() && !IsLoading() && GetPlayMode() == eRPM_Racing &&
           matches(
           CareerRace::ConstructAbandonedMessage,
           CareerRace::ConstructAbandonedMessageSignature,
           sizeof(CareerRace::ConstructAbandonedMessageSignature)) &&
           matches(
           CareerRace::SendRaceFlowMessage, CareerRace::SendRaceFlowMessageSignature, sizeof(CareerRace::SendRaceFlowMessageSignature)) &&
           matches(
           CareerRace::ConstructUnpauseEvent,
           CareerRace::ConstructUnpauseEventSignature,
           sizeof(CareerRace::ConstructUnpauseEventSignature)) &&
           matches(
           game::address::function::AllocateEvent,
           profile::kExpectedAllocateEventPrologue,
           sizeof(profile::kExpectedAllocateEventPrologue));
}

bool GRaceStatusView::LeavePoliceOperation() const
{
    if (!CanLeavePoliceOperation())
    {
        return false;
    }
    // Pause-menu "quit race to free roam", 550319..550369: EUnPause then
    // MNotifyRaceAbandoned to the race-flow recipient. The script owns world
    // teardown. Deliberately omit 603220: it erases the RACER's rival-series
    // records. This path is for failed police operations, never boss victories.
    void* event = reinterpret_cast<TAllocateEvent>(GameMemory::Rebase(game::address::function::AllocateEvent))(
    CareerRace::UnpauseEventSize);
    if (!GameMemory::IsReadable(event, CareerRace::UnpauseEventSize))
    {
        return false;
    }
    reinterpret_cast<void*(CPA_THISCALL*)(void*)>(GameMemory::Rebase(CareerRace::ConstructUnpauseEvent))(event);
    alignas(CareerRace::MessageAlignment) std::uint32_t message[CareerRace::AbandonedMessageWords]{};
    reinterpret_cast<void*(CPA_THISCALL*)(void*)>(GameMemory::Rebase(CareerRace::ConstructAbandonedMessage))(message);
    reinterpret_cast<void(CPA_THISCALL*)(void*, std::uint32_t)>(GameMemory::Rebase(CareerRace::SendRaceFlowMessage))(
    message, CareerRace::RaceFlowRecipient);
    return true;
}

float GRaceStatusView::GetMaximumHeatLevel() const
{
    return IsRacing() ? GRaceParametersView(GetParameters()).GetMaximumHeatLevel() : 0.0f;
}

std::uint32_t GRaceStatusView::GetCareerCashReward() const
{
    // Native winner path 0x611B84 requires context 2 (Career), calls
    // 0x5FB920 at 0x611BA5, truncates ST(0) through _ftol at 0x611BAA,
    // then credits UserProfile+0xB4. Quick Race and Challenge give no XP.
    if (!IsValid() || game::Field<const int>(m_pNativeStatus, game::layout::RaceContext) != game::race_context::Career)
    {
        return 0u;
    }
    return GRaceParametersView(GetParameters()).GetCashReward();
}

int GRaceStatusView::GetRacerCount() const
{
    if (!IsValid())
    {
        return 0;
    }
    int count = game::Field<const int>(m_pNativeStatus, game::layout::RaceCount);
    if (count < 0)
    {
        return 0;
    }
    return count > MAX_RACERS ? MAX_RACERS : count;
}

bool GRaceStatusView::UpdateRanks() const
{
    // Race -> freeroam may retain racers after clearing mRaceParms.
    // The stock rank update dereferences those parameters without checking.
    if (!GetParameters())
    {
        return false;
    }
    using Function = void(CPA_THISCALL*)(NativeType*);
    const auto function = reinterpret_cast<Function>(GameMemory::Rebase(
        game::address::function::RaceStatusUpdateRanks
    ));
    function(m_pNativeStatus);
    return true;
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

    const auto showMessage = reinterpret_cast<TShowRaceOverMessage>(GameMemory::Rebase(
        game::address::function::ShowRaceOverMessage
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<void*>(showMessage)))
    {
        return false;
    }

    showMessage();
    return true;
}

bool GRaceStatusView::ShowPostRaceResults() const
{
    // EShowRaceOverMessage and EShowResults are distinct native events. The
    // former displays the position banner; the latter synchronously opens
    // PostRace_Results.fng. Police objectives do not pass through the stock
    // HUD action that normally constructs EShowResults, so reproduce that
    // final event explicitly.
    const auto allocateAddress = GameMemory::Rebase(game::address::function::AllocateEvent);
    const auto constructAddress = GameMemory::Rebase(game::address::function::ConstructShowResultsEvent);
    const auto* allocateCode = reinterpret_cast<const std::uint8_t*>(allocateAddress);
    const auto* constructCode = reinterpret_cast<const std::uint8_t*>(constructAddress);
    if (!IsValid() || !GameMemory::IsReadable(allocateCode, sizeof(profile::kExpectedAllocateEventPrologue)) ||
        std::memcmp(
            allocateCode,
            profile::kExpectedAllocateEventPrologue,
            sizeof(profile::kExpectedAllocateEventPrologue)
        ) != 0 || !GameMemory::IsReadable(constructCode, sizeof(profile::kExpectedConstructShowResultsEventPrologue)) ||
        std::memcmp(
            constructCode,
            profile::kExpectedConstructShowResultsEventPrologue,
            sizeof(profile::kExpectedConstructShowResultsEventPrologue)
        ) != 0)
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

    void* pEvent = reinterpret_cast<TAllocateEvent>(allocateAddress)(SHOW_RESULTS_EVENT_SIZE);
    if (!GameMemory::IsReadable(pEvent, SHOW_RESULTS_EVENT_SIZE))
    {
        return false;
    }

    reinterpret_cast<TConstructShowResultsEvent>(constructAddress)(pEvent, POST_RACE_RESULTS, RESPECT_FRONTEND_GATE);
    return true;
}

bool GRaceStatusView::ShowWinningPostRaceScreen() const
{
    const auto address = GameMemory::Rebase(game::address::function::ShowWinningPostRaceScreen);
    const auto* code = reinterpret_cast<const std::uint8_t*>(address);
    if (!IsValid() || !GetParameters() || !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(address)) || !
        GameMemory::IsReadable(code, sizeof(profile::kExpectedShowWinningPostRaceScreen)) || std::memcmp(
            code,
            profile::kExpectedShowWinningPostRaceScreen,
            sizeof(profile::kExpectedShowWinningPostRaceScreen)
        ) != 0)
    {
        return false;
    }
    if (!SetActivelyRacing(false))
    {
        return false;
    }
    using Function = void(CPA_CDECL*)();
    reinterpret_cast<Function>(address)();
    return true;
}

bool GRaceStatusView::QueueBossRaceVictory(native::ISimable* player, std::uint32_t& queuedActivityKey) const
{
    constexpr std::size_t COMPACT_RECORD_OFFSET = 0x04u;
    constexpr int WINNING_PLACE = 1;
    queuedActivityKey = 0u;
    native::GRaceParameters* parameters = GetParameters();
    if (!IsValid() || IsLoading() || GetPlayMode() != eRPM_Racing || !GetBlacklistOpponentBin() || !FindRacer(player).
        IsFinished() || !GameMemory::IsReadable(parameters, 8u))
    {
        return false;
    }
    // SetRaceActivity (6031F0 -> 600A20) uses compact record+0 as the
    // activity key. Record+14 is a different key used for career wins.
    const auto* record = game::Field<const std::uint32_t*>(parameters, COMPACT_RECORD_OFFSET);
    if (!GameMemory::IsReadable(record))
    {
        return false;
    }
    const GActivityView activity(record[0]);
    if (!activity.NotifyRacePlacement(player, WINNING_PLACE))
    {
        return false;
    }
    queuedActivityKey = activity.GetKey();
    return true;
}

GRacerInfoView GRaceStatusView::GetRacer(int nIndex) const
{
    return nIndex >= 0 && nIndex < GetRacerCount() ? GRacerInfoView(m_pNativeStatus, nIndex) : GRacerInfoView();
}

GRacerInfoView GRaceStatusView::FindRacer(native::ISimable* pSimable) const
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

bool GRaceStatusView::ContainsRacer(native::ISimable* pSimable) const
{
    return FindRacer(pSimable).IsValid();
}
} // namespace cpa::nfs
