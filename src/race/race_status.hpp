#pragma once

#include "race/race_status_enums.hpp"

#include "platform/mw05/types.hpp"
#include "race/race_parameters.hpp"

#include <cstddef>
#include <cstdint>

namespace cpa::nfs
{
class GRacerInfoView final
{
public:
    using NativeType = native::GRacerInfo;
    GRacerInfoView();
    GRacerInfoView(native::GRaceStatus* pRaceStatus, int nIndex);

    bool IsValid() const;
    NativeType* GetNativeObject() const;
    int GetIndex() const;
    NFSPluginSDK::MW05::ISimable* GetSimable() const;

    bool IsKnockedOut() const;
    bool IsTotalled() const;
    bool IsEngineBlown() const;
    bool IsBusted() const;
    bool IsChallengeComplete() const;
    bool IsFinished() const;
    bool DidNotFinish() const;
    bool IsDisabled() const;
    bool IsEliminated() const;
    bool IsAvailablePursuitTarget() const;
    bool PublishBustedDidNotFinish() const;
    bool PublishFinished() const;
    bool PublishDidNotFinish() const;
    int GetRanking() const;
    // Local field update matching both ranking columns used by UpdateRanks.
    // Does not run native ranking calculation or finish/reward processing.
    bool SetRanking(int ranking) const;

private:
    bool ReadFlag(std::size_t nOffset) const;
    bool WriteFlag(std::size_t nOffset, bool bValue) const;

    NFSPluginSDK::MW05::GRaceStatus* m_pRaceStatus = nullptr;
    int m_nIndex = -1;
};

// Non-owning view over the global GRaceStatus singleton. All recovered offsets
// and the racer-handle/index distinction are contained in this class.
class GRaceStatusView final
{
public:
    using NativeType = NFSPluginSDK::MW05::GRaceStatus;
    static constexpr int MaximumRacers = 16;
    GRaceStatusView();
    explicit GRaceStatusView(NativeType* pNativeStatus);

    static GRaceStatusView Get();

    bool IsValid() const;
    NativeType* GetNativeObject() const;
    bool IsLoading() const;
    ERacePlayMode GetPlayMode() const;
    RaceContext GetContext() const;
    bool IsActivelyRacing() const;
    bool IsFreeroam() const;
    bool IsRacing() const;
    bool IsRaceTimerRunning() const;
    bool IsDrivingSessionActive() const;
    bool SetActivelyRacing(bool bActive) const;

    native::GRaceParameters* GetParameters() const;
    int GetRaceType() const;
    // Native Blacklist number (15 Sonny .. 1 Razor), zero for other events.
    int GetBlacklistOpponentBin() const;
    bool IsFinalBossRace() const;
    // Native unpause/abandon-message sequence; preserves rival-series records.
    bool CanNotifyRaceAbandoned() const;
    bool NotifyRaceAbandoned() const;
    float GetMaximumHeatLevel() const;
    std::uint32_t GetCareerCashReward() const;
    int GetRacerCount() const;
    // false when the current race has no parameters; no native call is made.
    bool UpdateRanks() const;
    bool ShowRaceOverMessage() const;
    bool ShowPostRaceResults() const;
    bool ShowWinningPostRaceScreen() const;
    GRacerInfoView GetRacer(int nIndex) const;
    GRacerInfoView FindRacer(native::ISimable* pSimable) const;
    bool ContainsRacer(native::ISimable* pSimable) const;

private:
    NativeType* m_pNativeStatus = nullptr;
};
} // namespace cpa::nfs
