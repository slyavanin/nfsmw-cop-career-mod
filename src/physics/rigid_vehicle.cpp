#include "physics/rigid_vehicle.hpp"
#include "vehicle/vehicle.hpp"
#include <NFSMODSDK/Game.MW05/Abi/RacerRecovery.h>
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
IRigidVehicleView IRigidVehicleView::Find(const IVehicleView& vehicle)
{
    return IRigidVehicleView(
        static_cast<native::IRigidVehicle*>(vehicle.FindInterface(mw05::abi::RacerRecovery::RigidVehicleHandle))
    );
}

bool IRigidVehicleView::ReadInvulnerability(int& state) const
{
    using Get = int(NFSMOD_THISCALL*)(native::IRigidVehicle*);
    const auto get = GameMemory::GetExecutableVirtualFunction<Get>(
        m_object,
        mw05::abi::RacerRecovery::GetInvulnerabilitySlot
    );
    if (!get)
    {
        return false;
    }
    state = get(m_object);
    return true;
}
} // namespace cpa::nfs
