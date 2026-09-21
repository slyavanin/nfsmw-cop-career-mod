#pragma once

#include "platform/mw05/types.hpp"

namespace cpa::runtime
{
enum class BossOperationResult
{
    None,
    Arrested,
    Escaped,
    UnitDisabled
};

struct BossOperationState
{
    int opponentBin = 0;
    bool briefingPending = false;
    BossOperationResult result = BossOperationResult::None;
    bool exitFailureLogged = false;
};

struct RaceStartState
{
    // Readiness stays latched after countdown so pausing does not end pursuits.
    // The owner resets this at every new racing interval, even if event is reused.
    native::GRaceParameters* event = nullptr;
    bool gameplayReady = false;
    bool deferredLogged = false;
};
} // namespace cpa::runtime
