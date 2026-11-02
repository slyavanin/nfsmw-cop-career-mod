#pragma once
#include "platform/sdk.hpp"

#include <NFSMODSDK/Game.MW05/Vehicle/CarCustomization.h>
#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>

namespace cpa::nfs
{
enum class RacerCreationStatus
{
    Created,
    Unsupported,
    InvalidRequest,
    NativeFailure
};

struct RacerCreationResult
{
    RacerCreationStatus status = RacerCreationStatus::InvalidRequest;
    ISimable simable;
};

class RacerFactory final
{
public:
    static bool IsAvailable();
    // Created means construction only. Caller owns loading/activation and keeps
    // customization stable for the lifetime of the returned native vehicle.
    // Desired performance is separate from OpponentGenerator's model selection.
    static RacerCreationResult Create(
        std::uint32_t modelKey,
        const Vector3& position,
        const Vector3& heading,
        CarCustomization& customization,
        const VehiclePerformance& desiredPerformance,
        bool useStockSetup = false
    );
};
}
