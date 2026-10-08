#pragma once
#include "career/player_car_database.hpp"
#include "vehicle/car/customization/performance_parts.hpp"
#include <cstdint>

namespace cpa::nfs
{
// Frontend-thread price providers. Returning false preserves the native price.
// Providers run for each query; neither native pointers nor profile state are retained.
class VehiclePrices final
{
public:
    using CarPriceOverride = bool (*)(CarRecordView car, std::uint32_t& price);
    using PartPriceOverride = bool (*)(CarCustomizeManagerView manager, SelectablePartView part, int& price);
    // Installs a checked native hook on first use. nullptr restores future native queries.
    // Register before opening the shop: existing selections/cart entries retain cached prices.
    static bool SetCarPriceOverride(CarPriceOverride provider);
    static bool SetPartPriceOverride(PartPriceOverride provider);
};
} // namespace cpa::nfs
