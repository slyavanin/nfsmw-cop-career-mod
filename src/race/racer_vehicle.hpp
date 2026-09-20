#pragma once
#include "vehicle/vehicle.hpp"
namespace cpa::nfs
{
// Borrowed vehicle; streaming and world teardown retain ownership.
class RacerVehicle final
{
public:
    explicit RacerVehicle(
    IVehicleView vehicle) :
        m_vehicle(vehicle)
    {
    }
    static bool IsAvailable();
    bool CanQueryLoading() const;
    bool IsLoading() const;
    bool Deactivate() const;
    bool PrepareForPlacement() const;
    bool PlaceAndStart(const Vector3& position, const Vector3& heading, float speed) const;

private:
    IVehicleView m_vehicle;
};
} // namespace cpa::nfs
