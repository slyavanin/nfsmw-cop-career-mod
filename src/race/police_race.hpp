#pragma once

#include "platform/atomic_pointer.hpp"

#include "platform/mw05/types.hpp"

#include <windows.h>
#include <array>

#include "race/police_race_controller.hpp"
#include "race/race_state.hpp"
#include "race/race_results_presentation.hpp"

namespace cpa::runtime
{
class CRaceSystem;
}

namespace cpa
{
struct SPoliceRaceRuntime
{
    DWORD m_dwNextPursuit = 0;
    bool m_bResolutionInProgress = false;
    bool m_bFinishSuppressionLogged = false;
};

// Event-scoped police objective and finish-line roster. The event pointer is
// used as the publication token so stale racers cannot leak across restarts.
class CPoliceRace final
{
public:
    static constexpr int MAX_RACERS = 16;

    CPoliceRace();

    void Reset();
    std::uint64_t GetInterval() const
    {
        return m_interval;
    }
    void ClearFinishedOpponents();
    bool AddArrestedOpponent(native::GRaceParameters* pEvent, native::ISimable* pRacer);
    bool IsArrestedOpponent(native::GRaceParameters* pEvent, native::ISimable* pRacer) const;
    int GetArrestedOpponentCount() const;
    native::ISimable* GetArrestedOpponent(int nIndex) const;
    bool AddFinishedOpponent(native::GRaceParameters* pEvent, native::ISimable* pRacer);
    bool IsFinishedOpponent(native::GRaceParameters* pEvent, native::ISimable* pRacer) const;
    int GetFinishedOpponentCount() const;
    native::ISimable* GetFinishedOpponent(int nIndex) const;
    PoliceRacePursuitState ClassifyPursuit(native::IPursuit* pPursuit) const;

    PoliceRaceController& GetRules();
    const PoliceRaceController& GetRules() const;
    SPoliceRaceRuntime& GetRuntime();

private:
    friend class runtime::CRaceSystem;
    runtime::RaceStartState m_start;
    runtime::BossOperationState m_boss;
    runtime::RaceResultsPresentation m_results;
    std::uint64_t m_interval = 0;
    void ResetInterval();
    std::uint32_t m_profileIdentity = 0;
    void BeginInterval(std::uint32_t profileIdentity);
    bool PublishEvent(native::GRaceParameters* pEvent);

    // Both outcomes retain unique racers in insertion order for this event.
    struct ResolvedOpponents
    {
        bool Add(native::ISimable* racer);
        bool Contains(native::ISimable* racer) const;
        native::ISimable* Get(int index) const;

        std::array<native::ISimable*, MAX_RACERS> racers{};
        int count = 0;
    };

    PoliceRaceController m_rules;
    SPoliceRaceRuntime m_runtime;
    AtomicPointer<native::GRaceParameters> m_pResolvedEvent;
    ResolvedOpponents m_arrestedOpponents;
    ResolvedOpponents m_finishedOpponents;
};
} // namespace cpa
