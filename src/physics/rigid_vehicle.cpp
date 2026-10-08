#include "physics/rigid_vehicle.hpp"
#include "vehicle/vehicle.hpp"
#include "platform/mw05/racer_recovery.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
IRigidVehicleView IRigidVehicleView::Find(const IVehicleView& vehicle)
{
    return IRigidVehicleView(
        static_cast<native::IRigidVehicle*>(vehicle.FindInterface(game::mw05::RacerRecovery::RigidVehicleHandle))
    );
}

bool IRigidVehicleView::ReadInvulnerability(int& state) const
{
    using Get = int(CPA_THISCALL*)(native::IRigidVehicle*);
    const auto get = GameMemory::GetExecutableVirtualFunction<Get>(
        m_object,
        game::mw05::RacerRecovery::GetInvulnerabilitySlot
    );
    if (!get)
    {
        return false;
    }
    state = get(m_object);
    return true;
}
} // namespace cpa::nfs
