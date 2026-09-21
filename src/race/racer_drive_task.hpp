#pragma once

#include "platform/mw05/types.hpp"
#include "physics/rigid_body.hpp"

namespace cpa::nfs
{
// Local name for the task consumed by RacerDriveTaskUpdate. The complete
// native class identity/layout is not claimed. Use only during its callback.
class RacerDriveTaskView final
{
public:
    explicit RacerDriveTaskView(void* task) :
        m_task(task)
    {
    }

    bool IsValid() const;
    native::IVehicle* GetVehicle() const;
    IRigidBodyView GetRigidBody() const;
    void Update(float dt) const;

private:
    void* m_task = nullptr;
};
} // namespace cpa::nfs
