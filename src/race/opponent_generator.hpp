#pragma once
#include "platform/sdk.hpp"

#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>
#include <cstdint>
#include <vector>

namespace cpa::nfs
{
enum class OpponentGenerationStatus
{
    Success,
    Unsupported,
    InvalidRequest,
    AllocationFailed,
    NoCandidates
};

struct OpponentGenerationResult
{
    OpponentGenerationStatus status = OpponentGenerationStatus::InvalidRequest;
    std::vector<std::uint32_t> modelKeys;
};

// Native InitRacers model selection. No GRaceStatus/GRacerInfo is created.
class OpponentGenerator final
{
public:
    static bool IsAvailable();
    // May return fewer models than requested. Owns and releases the native list.
    static OpponentGenerationResult Generate(const VehiclePerformance& selectionPerformance, unsigned count);
};
}
