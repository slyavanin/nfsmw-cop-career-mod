#pragma once

#include "nfs/collision_filters.hpp"

namespace cpa::nfs
{
class CPhysicsSystem final
{
private:
    CPlayerBarrierFilter m_playerBarriers;
    CCameraBarrierFilter m_cameraBarriers;

public:
    CPhysicsSystem() = default;
    CPhysicsSystem(const CPhysicsSystem&) = delete;
    CPhysicsSystem& operator=(const CPhysicsSystem&) = delete;

    CPlayerBarrierFilter* const pPlayerBarriers = &m_playerBarriers;
    CCameraBarrierFilter* const pCameraBarriers = &m_cameraBarriers;
    bool StopRigidBody(void* body) const;
    bool HasDirectViewOf(const IVehicleView& observer, const IVehicleView& target) const;
};
} // namespace cpa::nfs
