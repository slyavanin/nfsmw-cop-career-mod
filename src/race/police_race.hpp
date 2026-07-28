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
    bool AddFinishedOpponent(void* pEvent, void* pRacer);
    bool IsFinishedOpponent(void* pEvent, void* pRacer) const;
    int GetFinishedOpponentCount() const;
    PoliceRacePursuitState ClassifyPursuit(void* pPursuit) const;

    PoliceRaceController& GetRules();
    SPoliceRaceRuntime& GetRuntime();

private:
    PoliceRaceController m_rules;
    SPoliceRaceRuntime m_runtime;
    void* volatile m_pFinishedEvent = nullptr;
    void* m_pFinishedOpponents[MAX_RACERS]{};
    int m_nFinishedOpponentCount = 0;
};

} // namespace cpa
