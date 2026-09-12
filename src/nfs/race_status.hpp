#pragma once

#include "nfs/enums/race_status_enums.hpp"

#include "nfs/mw05/types.hpp"

#include <cstddef>
#include <cstdint>

namespace cpa::nfs
{
class GRacerInfoView final
{
public:
    GRacerInfoView();
    GRacerInfoView(void* pRaceStatus, int nIndex);

    bool IsValid() const;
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
    GRaceStatusView();
    explicit GRaceStatusView(void* pNativeStatus);

    static GRaceStatusView Get();

    bool IsValid() const;
    NativeType* GetNativeObject() const;
    bool IsLoading() const;
    ERacePlayMode GetPlayMode() const;
    bool IsActivelyRacing() const;
    bool IsFreeroam() const;
    bool IsRacing() const;
    bool IsRaceTimerRunning() const;
    bool IsDrivingSessionActive() const;
    bool SetActivelyRacing(bool bActive) const;
    bool PublishPoliceResult(void* pPlayer, bool bVictory) const;
    bool EnsureBlacklistRaceWin(void* player) const;

    void* GetParameters() const;
    int GetRaceType() const;
    // Native Blacklist number (15 Sonny .. 1 Razor), zero for other events.
    int GetBlacklistOpponentBin() const;
    bool CanLeavePoliceOperation() const;
    bool LeavePoliceOperation() const;
    float GetMaximumHeatLevel() const;
    std::uint32_t GetCareerCashReward() const;
    int GetRacerCount() const;
    bool ShowRaceOverMessage() const;
    bool ShowPostRaceResults() const;
    bool ShowWinningPostRaceScreen() const;
    bool NotifyPoliceRacePlacement(void* player, std::uint32_t& activityKey) const;
    GRacerInfoView GetRacer(int nIndex) const;
    GRacerInfoView FindRacer(void* pSimable) const;
    bool ContainsRacer(void* pSimable) const;

private:
    NativeType* m_pNativeStatus = nullptr;
};
} // namespace cpa::nfs
