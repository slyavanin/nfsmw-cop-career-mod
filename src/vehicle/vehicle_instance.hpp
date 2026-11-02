#pragma once
#include "platform/sdk.hpp"

#include "vehicle/vehicle.hpp"
#include "pursuit/perpetrator.hpp"
#include "vehicle/helicopter/helicopter.hpp"

namespace cpa
{
// Borrowed interfaces captured together from one vehicle. Does not extend native
// lifetime: persistent users must keep their existing world/lifecycle guards.
class CVehicle final
{
public:
    CVehicle() = default;
    explicit CVehicle(native::IVehicle* vehicle);
    static CVehicle CreateFromSimable(native::ISimable* simable);

    // A captured binding, not a guarantee that a retired native object is alive.
    bool IsValid() const;
    bool IsSame(const CVehicle& other) const;
    native::IVehicle* GetNativeVehicle() const { return m_pVehicle; }
    native::ISimable* GetNativeSimable() const { return m_pSimable; }
    nfs::IVehicleAIView GetAI() const { return GetVehicle().GetAIVehiclePtr(); }
    CHelicopter GetHelicopter() const;
    // Names are borrowed from the native vehicle and retain its lifetime.
    const char* GetVehicleName() const { return GetVehicle().GetVehicleName(); }
    const char* GetDisplayName() const { return GetVehicle().GetDisplayName(); }
    bool TryGetPosition(Vector3& position) const;
    bool ComputeHeading(Vector3& heading) const { return GetVehicle().ComputeHeading(heading); }
    bool GetPerformance(nfs::VehiclePerformance& performance) const { return GetVehicle().GetPerformance(performance); }
    bool IsPoliceVehicle() const { return GetVehicle().IsPoliceVehicle(); }
    nfs::IPerpetratorView GetPerpetrator() const;

    bool IsActive() const { return GetVehicle().IsActive(); }
    bool IsDestroyed() const { return GetVehicle().IsDestroyed(); }
    float GetAbsoluteSpeed() const { return GetVehicle().GetAbsoluteSpeed(); }
    bool RequestDespawn() const { return GetSimable().RequestDespawn(); }

private:
    nfs::IVehicleView GetVehicle() const { return nfs::IVehicleView(m_pVehicle); }
    nfs::ISimableView GetSimable() const { return nfs::ISimableView(m_pSimable); }
    native::ISimable* m_pSimable = nullptr;
    native::IVehicle* m_pVehicle = nullptr;
};
} // namespace cpa
