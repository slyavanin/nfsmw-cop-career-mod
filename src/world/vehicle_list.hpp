#pragma once
#include "platform/sdk.hpp"

#include "vehicle/vehicle.hpp"

#include <array>
#include <cstddef>

namespace cpa::nfs
{
// Local snapshot of the native All vehicle bucket, including loading cars.
// Borrowed identities: use within the current callback, never across world loading.
class VehicleList final
{
public:
    static constexpr std::size_t Capacity = 512;
    static VehicleList Capture();

    bool IsValid() const
    {
        return m_valid;
    }

    int GetCount() const
    {
        return m_count;
    }

    native::IVehicle* GetIdentity(int index) const;
    IVehicleView GetVehicle(int index) const;
    IVehicleView Find(native::IVehicle* identity) const;

private:
    std::array<native::IVehicle*, Capacity> m_vehicles{};
    int m_count = 0;
    bool m_valid = false;
};
} // namespace cpa::nfs
