#include "platform/sdk.hpp"
#include "vehicle/vehicle_instance.hpp"
#include <NFSMODSDK/Game.MW05/Abi/Helicopter.h>

namespace cpa
{
CVehicle::CVehicle(native::IVehicle* vehicle)
{
    const nfs::IVehicleView view(vehicle);
    const auto simable = view.GetSimable().GetNativeObject();
    if (simable)
    {
        m_pVehicle = vehicle;
        m_pSimable = simable;
    }
}

CVehicle CVehicle::CreateFromSimable(native::ISimable* simable)
{
    const CVehicle vehicle(nfs::ISimableView(simable).GetVehicle().GetNativeObject());
    return vehicle.GetNativeSimable() == simable ? vehicle : CVehicle{};
}

bool CVehicle::IsValid() const
{
    return m_pVehicle && m_pSimable;
}

bool CVehicle::IsSame(const CVehicle& other) const
{
    return m_pVehicle == other.m_pVehicle && m_pSimable == other.m_pSimable;
}

bool CVehicle::TryGetPosition(Vector3& position) const
{
    const auto* nativePosition = GetVehicle().GetPosition();
    if (!nativePosition)
    {
        return false;
    }
    position = *nativePosition;
    return true;
}

nfs::IPerpetratorView CVehicle::GetPerpetrator() const
{
    return nfs::IPerpetratorView::Find(GetVehicle());
}

CHelicopter CVehicle::GetHelicopter() const
{
    return CHelicopter(static_cast<native::IAIHelicopter*>(
        GetVehicle().FindInterface(mw05::abi::HelicopterInterfaceHandle)));
}
} // namespace cpa
