#pragma once

#include <windows.h>

#include "race/police_race_controller.hpp"

namespace cpa
{

struct SPoliceRaceRuntime
{
    DWORD m_dwNextPursuit = 0;
    bool m_bResolutionInProgress = false;
    bool m_bFinishSuppressionLogged = false;
    void* m_pSearchSuppressionLoggedPursuit = nullptr;
};

// Event-scoped police objective and finish-line roster. The event pointer is
// used as the publication token so stale racers cannot leak across restarts.
class CPoliceRace final
{
public:
    static constexpr int MAX_RACERS = 16;

    CPoliceRace();

    void Reset();
    void ClearFinishedOpponents();
    bool AddArrestedOpponent(void* pEvent, void* pRacer);
    bool IsArrestedOpponent(void* pEvent, void* pRacer) const;
    int GetArrestedOpponentCount() const;
    void* GetArrestedOpponent(int nIndex) const;
    bool AddFinishedOpponent(void* pEvent, void* pRacer);
    bool IsFinishedOpponent(void* pEvent, void* pRacer) const;
    int GetFinishedOpponentCount() const;
    void* GetFinishedOpponent(int nIndex) const;
    PoliceRacePursuitState ClassifyPursuit(void* pPursuit) const;

    PoliceRaceController& GetRules();
    SPoliceRaceRuntime& GetRuntime();

private:
    bool PublishEvent(void* pEvent);
    bool ContainsResolvedOpponent(
        void* const* pOpponents,
        int nOpponentCount,
        void* pRacer) const;

    PoliceRaceController m_rules;
    SPoliceRaceRuntime m_runtime;
    void* volatile m_pResolvedEvent = nullptr;
    void* m_pArrestedOpponents[MAX_RACERS]{};
    int m_nArrestedOpponentCount = 0;
    void* m_pFinishedOpponents[MAX_RACERS]{};
    int m_nFinishedOpponentCount = 0;
};

} // namespace cpa
