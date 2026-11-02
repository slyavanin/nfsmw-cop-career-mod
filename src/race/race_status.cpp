#include "race/race_status.hpp"
#include "career/race_bin.hpp"
#include <NFSMODSDK/Game.MW05/Abi/CareerRace.h>
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Constants.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
using CareerRace = mw05::abi::CareerRace;

namespace
{
constexpr int MAX_RACERS = GRaceStatusView::MaximumRacers;

using TGetGameElement = native::ISimable*(NFSMOD_CDECL*)(int);
using TShowRaceOverMessage = void(NFSMOD_CDECL*)();
using TAllocateEvent = void*(NFSMOD_CDECL*)(std::size_t);
using TConstructShowResultsEvent = void*(NFSMOD_THISCALL*)(void*, int, bool);
using TSetActivelyRacing = void(NFSMOD_THISCALL*)(native::GRaceStatus*, bool);

native::ISimable* GetRacerSimable(int nIndex)
{
    if (nIndex < 0 || nIndex >= MAX_RACERS)
    {
        return nullptr;
    }
    const auto getRacer = reinterpret_cast<TGetGameElement>(GameMemory::Rebase(
        mw05::address::function::GetRacerGameElement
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
    return GetNativeObject() != nullptr;
}

GRacerInfoView::NativeType* GRacerInfoView::GetNativeObject() const
{
    if (!m_pRaceStatus || m_nIndex < 0 || m_nIndex >= MAX_RACERS)
    {
        return nullptr;
    }
    auto* record = reinterpret_cast<std::uint8_t*>(m_pRaceStatus) + mw05::layout::RaceInfo + m_nIndex *
                   mw05::layout::RaceInfoStride;
    return GameMemory::IsReadable(record, mw05::layout::RaceInfoStride)
               ? reinterpret_cast<NativeType*>(record)
               : nullptr;
}

int GRacerInfoView::GetIndex() const
{
    return IsValid() ? m_nIndex : -1;
}

NFSMODSDK::MW05::ISimable* GRacerInfoView::GetSimable() const
{
    return IsValid() ? GetRacerSimable(m_nIndex) : nullptr;
}

bool GRacerInfoView::IsKnockedOut() const
{
    return ReadFlag(mw05::layout::RacerKnockedOut);
}

bool GRacerInfoView::IsTotalled() const
{
    return ReadFlag(mw05::layout::RacerTotalled);
}

bool GRacerInfoView::IsEngineBlown() const
{
    return ReadFlag(mw05::layout::RacerEngineBlown);
}

bool GRacerInfoView::IsBusted() const
{
    return ReadFlag(mw05::layout::RacerBusted);
}

bool GRacerInfoView::IsChallengeComplete() const
{
    return ReadFlag(mw05::layout::RacerChallengeComplete);
}

bool GRacerInfoView::IsFinished() const
{
    return ReadFlag(mw05::layout::RacerFinished);
}

bool GRacerInfoView::DidNotFinish() const
{
    return ReadFlag(mw05::layout::RacerDidNotFinish);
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
    return WriteFlag(mw05::layout::RacerBusted, true) && WriteFlag(mw05::layout::RacerDidNotFinish, true);
}

bool GRacerInfoView::PublishFinished() const
{
    return WriteFlag(mw05::layout::RacerFinished, true) && WriteFlag(mw05::layout::RacerDidNotFinish, false);
}

bool GRacerInfoView::PublishDidNotFinish() const
{
    return WriteFlag(mw05::layout::RacerFinished, false) && WriteFlag(mw05::layout::RacerDidNotFinish, true);
}

int GRacerInfoView::GetRanking() const
{
    const auto* record = GetNativeObject();
    return record ? mw05::GetField<int>(record, mw05::layout::RacerRanking) : 0;
}

bool GRacerInfoView::SetRanking(int ranking) const
{
    auto* record = GetNativeObject();
    if (!record || ranking < 1 || ranking > MAX_RACERS)
    {
        return false;
    }
    mw05::GetField<int>(record, mw05::layout::RacerRanking) = ranking;
    // UpdateRanks writes +0x14 only for a ranked participant (+0x04).
    mw05::GetField<int>(record, mw05::layout::RacerPublishedRanking) = mw05::GetField<int>(
                                                                        record,
                                                                        mw05::layout::RacerRankParticipant
                                                                    )
                                                                        ? ranking
                                                                        : 0;
    return true;
}

bool GRacerInfoView::ReadFlag(std::size_t nOffset) const
{
    const auto* record = GetNativeObject();
    return record && nOffset < mw05::layout::RaceInfoStride && mw05::GetField<std::uint8_t>(record, nOffset) != 0;
}

bool GRacerInfoView::WriteFlag(std::size_t nOffset, bool bValue) const
{
    auto* record = GetNativeObject();
    if (!record || nOffset >= mw05::layout::RaceInfoStride)
    {
        return false;
    }
    mw05::GetField<std::uint8_t>(record, nOffset) = bValue ? 1u : 0u;
    return true;
}

GRaceStatusView::GRaceStatusView() = default;

GRaceStatusView::GRaceStatusView(NativeType* pNativeStatus) :
    m_pNativeStatus(pNativeStatus)
{
}

GRaceStatusView GRaceStatusView::Get()
{
    auto** ppStatus = reinterpret_cast<native::GRaceStatus**>(GameMemory::Rebase(mw05::address::global::RaceStatus));
    return GameMemory::IsReadable(ppStatus) ? GRaceStatusView(*ppStatus) : GRaceStatusView();
}

bool GRaceStatusView::IsValid() const
{
    return GameMemory::IsReadable(m_pNativeStatus, mw05::layout::RaceActivelyRacing + 1);
}

GRaceStatusView::NativeType* GRaceStatusView::GetNativeObject() const
{
    return IsValid() ? m_pNativeStatus : nullptr;
}

bool GRaceStatusView::IsLoading() const
{
    return IsValid() && mw05::GetField<const std::uint8_t>(m_pNativeStatus, mw05::layout::RaceIsLoading) != 0;
}

ERacePlayMode GRaceStatusView::GetPlayMode() const
{
    if (!IsValid())
    {
        return eRPM_Unknown;
    }
    const int mode = mw05::GetField<const int>(m_pNativeStatus, mw05::layout::RacePlayMode);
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
    const auto context = mw05::GetField<int>(m_pNativeStatus, mw05::layout::RaceContext);
    return context >= 0 && context <= 2 ? static_cast<RaceContext>(context) : RaceContext::Unknown;
}

bool GRaceStatusView::IsActivelyRacing() const
{
    return IsValid() && mw05::GetField<const std::uint8_t>(m_pNativeStatus, mw05::layout::RaceActivelyRacing) != 0;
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
    return IsRacing() && mw05::GetField<const std::uint8_t>(m_pNativeStatus, mw05::layout::RaceTimerRunning) != 0;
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
    const auto address = GameMemory::Rebase(mw05::address::function::RaceStatusSetActivelyRacing);
    const auto* code = reinterpret_cast<const std::uint8_t*>(address);
    if (!IsValid() || !GameMemory::IsReadable(code, sizeof(mw05::profile::kExpectedRaceStatusSetActivelyRacingPrologue)) ||
        std::memcmp(
            code,
            mw05::profile::kExpectedRaceStatusSetActivelyRacingPrologue,
            sizeof(mw05::profile::kExpectedRaceStatusSetActivelyRacingPrologue)
        ) != 0)
    {
        return false;
    }
    reinterpret_cast<TSetActivelyRacing>(address)(m_pNativeStatus, bActive);
    return IsActivelyRacing() == bActive;
}

native::GRaceParameters* GRaceStatusView::GetParameters() const
{
    if (!IsValid())
    {
        return nullptr;
    }
    native::GRaceParameters* pParameters = mw05::GetField<native::GRaceParameters*>(
        m_pNativeStatus,
        mw05::layout::RaceParameters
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
    if (!IsValid() || mw05::GetField<int>(m_pNativeStatus, mw05::layout::RaceContext) != mw05::race_context::Career || !
        GameMemory::IsReadable(parameters, mw05::layout::RaceParametersReadableSize))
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
    void* index = mw05::GetField<void*>(parameters, CareerRace::ParametersIndex);
    if ((index && !GameMemory::IsReadable(index, CareerRace::IndexExtent)) || (!index && !GameMemory::IsReadable(
                                                                                   mw05::GetField<void
                                                                                       *>(
                                                                                       parameters,
                                                                                       CareerRace::ParametersAttributes
                                                                                   ),
                                                                                   CareerRace::AttributesExtent
                                                                               )) || !GameMemory::IsExecutableAddress(
            rivalCode
        ) || !GameMemory::IsReadable(rivalCode, sizeof(CareerRace::IsRivalRaceSignature)) || std::memcmp(
            rivalCode,
            CareerRace::IsRivalRaceSignature,
            sizeof(CareerRace::IsRivalRaceSignature)
        ))
    {
        return 0;
    }
    if (!reinterpret_cast<bool(NFSMOD_THISCALL*)(void*)>(GameMemory::Rebase(CareerRace::IsRivalRace))(parameters))
    {
        return 0;
    }

    return GRaceBinView::FindForEvent(parameters).GetNumber();
}

bool GRaceStatusView::IsFinalBossRace() const
{
    if (!GetBlacklistOpponentBin())
    {
        return false;
    }
    auto* parameters = GetParameters();
    // Frontend clones can have no compact index. Resolve their event through
    // the native attribute fallback, as career result recording already does.
    const auto eventKey = GRaceParametersView(parameters).GetEventKey();
    if (!eventKey)
    {
        return false;
    }
    const auto bin = GRaceBinView::FindForEvent(parameters);
    const auto count = bin.GetRivalRaceCount();
    if (!count)
    {
        return false;
    }
    const auto lastKey = bin.GetRivalRaceKey(count - 1u);
    return lastKey && lastKey == eventKey;
}

bool GRaceStatusView::CanNotifyRaceAbandoned() const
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
    return IsValid() && !IsLoading() && GetPlayMode() == eRPM_Racing && matches(
               CareerRace::ConstructAbandonedMessage,
               CareerRace::ConstructAbandonedMessageSignature,
               sizeof(CareerRace::ConstructAbandonedMessageSignature)
           ) && matches(
               CareerRace::SendRaceFlowMessage,
               CareerRace::SendRaceFlowMessageSignature,
               sizeof(CareerRace::SendRaceFlowMessageSignature)
           ) && matches(
               CareerRace::ConstructUnpauseEvent,
               CareerRace::ConstructUnpauseEventSignature,
               sizeof(CareerRace::ConstructUnpauseEventSignature)
           ) && matches(
               mw05::address::function::AllocateEvent,
               mw05::profile::kExpectedAllocateEventPrologue,
               sizeof(mw05::profile::kExpectedAllocateEventPrologue)
           );
}

bool GRaceStatusView::NotifyRaceAbandoned() const
{
    if (!CanNotifyRaceAbandoned())
    {
        return false;
    }
    // Pause-menu "quit race to free roam", 550319..550369: EUnPause then
    // MNotifyRaceAbandoned to the race-flow recipient. The script owns world
    // teardown. Deliberately omit 603220: it erases the RACER's rival-series
    // records. This sends abandonment, not race completion or victory.
    void* event = reinterpret_cast<TAllocateEvent>(GameMemory::Rebase(mw05::address::function::AllocateEvent))(
        CareerRace::UnpauseEventSize
    );
    if (!GameMemory::IsReadable(event, CareerRace::UnpauseEventSize))
    {
        return false;
    }
    reinterpret_cast<void*(NFSMOD_THISCALL*)(void*)>(GameMemory::Rebase(CareerRace::ConstructUnpauseEvent))(event);
    alignas(CareerRace::MessageAlignment) std::uint32_t message[CareerRace::AbandonedMessageWords]{};
    reinterpret_cast<void*(NFSMOD_THISCALL*)(void*)>(GameMemory::Rebase(CareerRace::ConstructAbandonedMessage))(message);
    reinterpret_cast<void(NFSMOD_THISCALL*)(void*, std::uint32_t)>(GameMemory::Rebase(CareerRace::SendRaceFlowMessage))(
        message,
        CareerRace::RaceFlowRecipient
    );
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
    if (!IsValid() || mw05::GetField<const int>(m_pNativeStatus, mw05::layout::RaceContext) != mw05::race_context::Career)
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
    int count = mw05::GetField<const int>(m_pNativeStatus, mw05::layout::RaceCount);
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
    using Function = void(NFSMOD_THISCALL*)(NativeType*);
    const auto function = reinterpret_cast<Function>(GameMemory::Rebase(
        mw05::address::function::RaceStatusUpdateRanks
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
        mw05::address::function::ShowRaceOverMessage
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
    const auto allocateAddress = GameMemory::Rebase(mw05::address::function::AllocateEvent);
    const auto constructAddress = GameMemory::Rebase(mw05::address::function::ConstructShowResultsEvent);
    const auto* allocateCode = reinterpret_cast<const std::uint8_t*>(allocateAddress);
    const auto* constructCode = reinterpret_cast<const std::uint8_t*>(constructAddress);
    if (!IsValid() || !GameMemory::IsReadable(allocateCode, sizeof(mw05::profile::kExpectedAllocateEventPrologue)) ||
        std::memcmp(
            allocateCode,
            mw05::profile::kExpectedAllocateEventPrologue,
            sizeof(mw05::profile::kExpectedAllocateEventPrologue)
        ) != 0 || !GameMemory::IsReadable(constructCode, sizeof(mw05::profile::kExpectedConstructShowResultsEventPrologue)) ||
        std::memcmp(
            constructCode,
            mw05::profile::kExpectedConstructShowResultsEventPrologue,
            sizeof(mw05::profile::kExpectedConstructShowResultsEventPrologue)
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
    const auto address = GameMemory::Rebase(mw05::address::function::ShowWinningPostRaceScreen);
    const auto* code = reinterpret_cast<const std::uint8_t*>(address);
    if (!IsValid() || !GetParameters() || !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(address)) || !
        GameMemory::IsReadable(code, sizeof(mw05::profile::kExpectedShowWinningPostRaceScreen)) || std::memcmp(
            code,
            mw05::profile::kExpectedShowWinningPostRaceScreen,
            sizeof(mw05::profile::kExpectedShowWinningPostRaceScreen)
        ) != 0)
    {
        return false;
    }
    if (!SetActivelyRacing(false))
    {
        return false;
    }
    using Function = void(NFSMOD_CDECL*)();
    reinterpret_cast<Function>(address)();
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
