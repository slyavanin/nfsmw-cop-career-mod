#pragma once

#include "nfs/mw05/types.hpp"

#include "core/constants/settings_constants.hpp"

#include <cstddef>

#include "pursuit/types/pursuit_target.hpp"

namespace cpa
{
struct SRacerHeatConfiguration
{
    bool m_bEnabled = true;
    float m_fFreeroamMinimum = settings_constant::DefaultMinimumHeatLevel;
    float m_fRaceMinimum = settings_constant::DefaultMinimumHeatLevel;
    float m_fFallbackMaximum = settings_constant::DefaultMaximumHeatLevel;
};

struct SRacerHeatUpdate
{
    int m_nAssigned = 0;
    int m_nRangesUpdated = 0;
    int m_nUnchanged = 0;
    int m_nUnavailable = 0;
    int m_nFailed = 0;
};

// Maintains target-specific IPerpetrator heat without taking ownership of any
// native racer. Cache entries exist only to suppress redundant profile
// rebuilds and are discarded when a target leaves the current world roster.
class CRacerHeatController final
{
public:
    static constexpr int MaxTrackedRacers = 16;

    void Configure(const SRacerHeatConfiguration& configuration);
    void Reset();

    SRacerHeatUpdate Synchronize(
        PursuitTarget* pTargets,
        int nTargetCount,
        bool bRaceContext,
        float fAuthoritativeMaximum
    );

    static float ClampMinimum(float fConfiguredMinimum, float fMaximum);

private:
    struct SEntry
    {
        native::ISimable* m_pSimable = nullptr;
        void* m_pPerpetrator = nullptr;
        float m_fAppliedHeat = 0.0f;
        bool m_bRaceContext = false;
    };

    SEntry* FindEntry(native::ISimable* pSimable);
    SEntry* AllocateEntry(native::ISimable* pSimable);
    void Prune(const PursuitTarget* pTargets, int nTargetCount);

    SRacerHeatConfiguration m_configuration;
    SEntry m_entries[MaxTrackedRacers]{};
};
} // namespace cpa
