#pragma once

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
    static CVehicle FromSimable(native::ISimable* simable);

    // A captured binding, not a guarantee that a retired native object is alive.
    bool IsValid() const;
    bool IsSame(const CVehicle& other) const;
    native::IVehicle* NativeVehicle() const { return m_pVehicle; }
    native::ISimable* NativeSimable() const { return m_pSimable; }
    nfs::IVehicleAIView GetAI() const { return Vehicle().GetAIVehiclePtr(); }
    CHelicopter GetHelicopter() const;
    // Names are borrowed from the native vehicle and retain its lifetime.
    const char* GetVehicleName() const { return Vehicle().GetVehicleName(); }
    const char* GetDisplayName() const { return Vehicle().GetDisplayName(); }
    bool TryGetPosition(Vector3& position) const;
    bool ComputeHeading(Vector3& heading) const { return Vehicle().ComputeHeading(heading); }
    bool GetPerformance(nfs::VehiclePerformance& performance) const { return Vehicle().GetPerformance(performance); }
    bool IsPoliceVehicle() const { return Vehicle().IsPoliceVehicle(); }
    nfs::IPerpetratorView GetPerpetrator() const;

    bool IsActive() const { return Vehicle().IsActive(); }
    bool IsDestroyed() const { return Vehicle().IsDestroyed(); }
    float GetAbsoluteSpeed() const { return Vehicle().GetAbsoluteSpeed(); }
    bool RequestDespawn() const { return Simable().RequestDespawn(); }

private:
    nfs::IVehicleView Vehicle() const { return nfs::IVehicleView(m_pVehicle); }
    nfs::ISimableView Simable() const { return nfs::ISimableView(m_pSimable); }
    native::ISimable* m_pSimable = nullptr;
    native::IVehicle* m_pVehicle = nullptr;
};
} // namespace cpa
