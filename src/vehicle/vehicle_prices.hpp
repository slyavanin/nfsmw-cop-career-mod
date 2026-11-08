#pragma once
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Career/PlayerCarDatabase.h>
#include <NFSMODSDK/Game.MW05/Vehicle/PerformanceParts.h>
#include <cstdint>

namespace cpa::nfs
{
// Frontend-thread price providers. Returning false preserves the native price.
// Providers run for each query; neither native pointers nor profile state are retained.
class VehiclePrices final
{
public:
    using CarPriceOverride = bool (*)(CarRecord car, std::uint32_t& price);
    using PartPriceOverride = bool (*)(CarCustomizeManager manager, SelectablePart part, int& price);
    // Installs a checked native hook on first use. nullptr restores future native queries.
    // Register before opening the shop: existing selections/cart entries retain cached prices.
    static bool SetCarPriceOverride(CarPriceOverride provider);
    static bool SetPartPriceOverride(PartPriceOverride provider);
};
} // namespace cpa::nfs
