#include "pursuit/racer_heat_controller.hpp"
#include "game/game.hpp"
#include "platform/sdk.hpp"

#include <algorithm>
#include <cmath>

#include <NFSMODSDK/Game.MW05/Pursuit/Perpetrator.h>
#include <NFSMODSDK/Game.MW05/Pursuit/Pursuit.h>
#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>

namespace cpa
{
namespace
{
constexpr float kHeatUpdateTolerance = 0.01f;

bool ContainsTarget(const PursuitTarget* pTargets, int nTargetCount, native::ISimable* pSimable)
{
    for (int index = 0; pTargets && index < nTargetCount; ++index)
    {
        if (pTargets[index].vehicle.GetNativeSimable() == pSimable)
        {
            return true;
        }
    }
    return false;
}
} // namespace

void CRacerHeatController::Configure(const SRacerHeatConfiguration& configuration)
{
    m_configuration = configuration;
}

void CRacerHeatController::Reset()
{
    for (auto& entry : m_entries)
    {
        entry = SEntry{};
    }
}

SRacerHeatUpdate CRacerHeatController::Synchronize(
    PursuitTarget* pTargets,
    int nTargetCount,
    bool bRaceContext,
    float fAuthoritativeMaximum
)
{
    SRacerHeatUpdate update{};
    if (!pTargets || nTargetCount <= 0)
    {
        Prune(nullptr, 0);
        return update;
    }

    if (nTargetCount > MaxTrackedRacers)
    {
        nTargetCount = MaxTrackedRacers;
    }
    Prune(pTargets, nTargetCount);
    if (!m_configuration.m_bEnabled)
    {
        return update;
    }

    const float fallbackMaximum = ClampMinimum(m_configuration.m_fFallbackMaximum, m_configuration.m_fFallbackMaximum);
    const bool authoritativeMaximumValid = bRaceContext && std::isfinite(fAuthoritativeMaximum) && fAuthoritativeMaximum
                                           >= 1.0f;
    const float maximum = authoritativeMaximumValid ? fAuthoritativeMaximum : fallbackMaximum;
    const float minimum = ClampMinimum(
        bRaceContext ? m_configuration.m_fRaceMinimum : m_configuration.m_fFreeroamMinimum,
        maximum
    );

    for (int index = 0; index < nTargetCount; ++index)
    {
        PursuitTarget& target = pTargets[index];
        // A completed arrest must not be promoted into a new Heat offence.
        if (target.arrestedInFreeRoam)
        {
            continue;
        }
        if (!target.vehicle.GetNativeSimable() || !target.vehicle.GetNativeVehicle())
        {
            ++update.m_nUnavailable;
            continue;
        }

        const auto& vehicle = target.vehicle;
        const nfs::IPerpetrator perpetrator = vehicle.GetPerpetrator();
        if (!perpetrator.IsValid())
        {
            ++update.m_nUnavailable;
            continue;
        }

        SEntry* entry = AllocateEntry(target.vehicle.GetNativeSimable());
        if (!entry)
        {
            ++update.m_nFailed;
            continue;
        }

        const float currentHeat = perpetrator.GetHeat();
        if (!std::isfinite(currentHeat) || currentHeat < 1.0f)
        {
            ++update.m_nFailed;
            continue;
        }

        // Freeroam scales the floor with this car's performance. In races,
        // MaxHeatLevel is an escalation ceiling, not a performance-based start
        // level: upgraded opponents must not immediately start at that ceiling.
        nfs::VehiclePerformance performance{};
        float vehicleMinimum = minimum;
        if (!bRaceContext && vehicle.GetPerformance(performance))
        {
            const float rating = (std::min(performance.topSpeed, 1.0f) + std::min(performance.handling, 1.0f) +
                                  std::min(performance.acceleration, 1.0f)) / 3.0f;
            vehicleMinimum += (maximum - minimum) * rating;
        }
        float targetMinimum = vehicleMinimum;
        const auto pursuit = g_pGame->pPursuit->GetPursuit(target.pursuit);
        if (pursuit.IsValid())
        {
            nfs::PursuitRuntimeState state{};
            if (!pursuit.ReadRuntimeState(state) || state.targetSimable != target.vehicle.GetNativeSimable() || !std::isfinite(
                    state.baseHeat
                ) || !std::isfinite(state.maximumHeat) || state.maximumHeat < 1.0f)
            {
                ++update.m_nUnavailable;
                continue;
            }
            if (nfs::IsCompletedPursuit(state.status, state.perpBusted))
            {
                continue;
            }

            // The native pursuit inherits career bounds independently of the
            // racer's heat. A ceiling of 2 and our minimum of 3 otherwise
            // make OnTask and this controller rebuild tiers back and forth.
            // Align the bounds, then let OnTask add its native fractional
            // increment using the installed escalation attributes.
            const float targetMaximum = authoritativeMaximumValid
                                            ? maximum
                                            : std::max(maximum, std::max(state.maximumHeat, currentHeat));
            targetMinimum = std::min(std::max(vehicleMinimum, state.baseHeat), targetMaximum);
            if (state.baseHeat != targetMinimum || state.maximumHeat != targetMaximum)
            {
                if (!pursuit.SetHeatRange(targetMinimum, targetMaximum))
                {
                    ++update.m_nFailed;
                    continue;
                }
                ++update.m_nRangesUpdated;
            }
        }

        // Seed the floor without discarding native fractional progress. The
        // fallback must not lower valid higher heat from extended Rework data.
        float requestedHeat = currentHeat < targetMinimum ? targetMinimum : currentHeat;
        if (authoritativeMaximumValid && requestedHeat > maximum)
        {
            requestedHeat = maximum;
        }

        const bool identityChanged = entry->m_pPerpetrator != perpetrator.GetNativeObject();
        const bool contextChanged = !identityChanged && entry->m_bRaceContext != bRaceContext;
        const bool heatChanged = std::fabs(requestedHeat - currentHeat) >= kHeatUpdateTolerance;
        if (!identityChanged && !contextChanged && !heatChanged)
        {
            entry->m_fAppliedHeat = currentHeat;
            ++update.m_nUnchanged;
            continue;
        }

        // Calling SetHeat again on a race/freeroam transition is intentional:
        // the native setter notices that context bit and rebuilds the cached
        // level/support profiles even when the numeric heat is unchanged.
        if (!perpetrator.SetHeat(requestedHeat))
        {
            ++update.m_nFailed;
            continue;
        }

        entry->m_pPerpetrator = perpetrator.GetNativeObject();
        entry->m_fAppliedHeat = requestedHeat;
        entry->m_bRaceContext = bRaceContext;
        ++update.m_nAssigned;
    }
    return update;
}

float CRacerHeatController::ClampMinimum(float fConfiguredMinimum, float fMaximum)
{
    if (!std::isfinite(fConfiguredMinimum) || fConfiguredMinimum < 1.0f)
    {
        return 1.0f;
    }
    if (!std::isfinite(fMaximum) || fMaximum < 1.0f)
    {
        return fConfiguredMinimum;
    }
    return fConfiguredMinimum > fMaximum ? fMaximum : fConfiguredMinimum;
}

CRacerHeatController::SEntry* CRacerHeatController::FindEntry(native::ISimable* pSimable)
{
    for (auto& entry : m_entries)
    {
        if (entry.m_pSimable == pSimable)
        {
            return &entry;
        }
    }
    return nullptr;
}

CRacerHeatController::SEntry* CRacerHeatController::AllocateEntry(native::ISimable* pSimable)
{
    if (SEntry* entry = FindEntry(pSimable))
    {
        return entry;
    }
    for (auto& entry : m_entries)
    {
        if (!entry.m_pSimable)
        {
            entry.m_pSimable = pSimable;
            return &entry;
        }
    }
    return nullptr;
}

void CRacerHeatController::Prune(const PursuitTarget* pTargets, int nTargetCount)
{
    for (auto& entry : m_entries)
    {
        if (entry.m_pSimable && !ContainsTarget(pTargets, nTargetCount, entry.m_pSimable))
        {
            entry = SEntry{};
        }
    }
}
} // namespace cpa
