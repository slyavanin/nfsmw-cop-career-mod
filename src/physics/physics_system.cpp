#include "physics/physics_system.hpp"

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/virtual_slots.hpp"

namespace cpa::nfs
{
bool CPhysicsSystem::StopRigidBody(
void* body
) const
{
    using SetVectorFn = void(CPA_THISCALL*)(void*, const Vector3*);
    const auto setAngular = GameMemory::VirtualFunction<SetVectorFn>(body, game::slot::RigidBodySetAngularVelocity);
    const auto setLinear = GameMemory::VirtualFunction<SetVectorFn>(body, game::slot::RigidBodySetLinearVelocity);
    if (
    !setAngular || !setLinear || !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(setAngular)) ||
    !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(setLinear)))
    {
        return false;
    }
    constexpr Vector3 zero{};
    // Native 0x68D014..0x68D03D sets angular velocity before linear velocity.
    setAngular(body, &zero);
    setLinear(body, &zero);
    return true;
}
} // namespace cpa::nfs
