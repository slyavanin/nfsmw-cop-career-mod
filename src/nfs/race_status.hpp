#pragma once

#include <cstddef>
#include <cstdint>

namespace cpa::nfs
{

enum ERacePlayMode
{
    eRPM_Freeroam = 0,
    eRPM_Racing = 1,
    eRPM_Unknown = -1
};

class CRacerInfo final
{
public:
    CRacerInfo();
    CRacerInfo(void* pRaceStatus, int nIndex);

    bool IsValid() const;
    int GetIndex() const;
    void* GetSimable() const;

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

    void* m_pRaceStatus = nullptr;
    int m_nIndex = -1;
};

// Non-owning view over the global GRaceStatus singleton. All recovered offsets
// and the racer-handle/index distinction are contained in this class.
class CRaceStatus final
{
public:
    CRaceStatus();
    explicit CRaceStatus(void* pNativeStatus);

    static CRaceStatus Get();

    bool IsValid() const;
    void* GetNativeObject() const;
    bool IsLoading() const;
    ERacePlayMode GetPlayMode() const;
    bool IsActivelyRacing() const;
    bool IsFreeroam() const;
    bool IsRacing() const;
    bool IsRaceTimerRunning() const;
    bool IsDrivingSessionActive() const;
    bool SetActivelyRacing(bool bActive) const;
    bool PublishPoliceResult(void* pPlayer, bool bVictory) const;

    void* GetParameters() const;
    int GetRaceType() const;
    float GetMaximumHeatLevel() const;
    std::uint32_t GetCareerCashReward() const;
    int GetRacerCount() const;
    bool ShowRaceOverMessage() const;
    bool ShowPostRaceResults() const;
    CRacerInfo GetRacer(int nIndex) const;
    CRacerInfo FindRacer(void* pSimable) const;
    bool ContainsRacer(void* pSimable) const;

private:
    void* m_pNativeStatus = nullptr;
};

} // namespace cpa::nfs
