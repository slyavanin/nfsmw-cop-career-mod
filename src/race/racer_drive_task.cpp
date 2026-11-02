#include "race/racer_drive_task.hpp"

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
bool RacerDriveTaskView::IsValid() const
{
    return GameMemory::IsReadable(m_task, mw05::layout::RacerDriveTaskReadableSize);
}

native::IVehicle* RacerDriveTaskView::GetVehicle() const
{
    // 0x418DF0 stores the vehicle interface at task +0x3C.
    return IsValid() ? mw05::GetField<native::IVehicle*>(m_task, mw05::layout::RacerDriveTaskVehicle) : nullptr;
}

IRigidBodyView RacerDriveTaskView::GetRigidBody() const
{
    // 0x42EEAC stores the result of Simable::GetRigidBody at task +0x48.
    return IRigidBodyView(
        IsValid() ? mw05::GetField<native::IRigidBody*>(m_task, mw05::layout::RacerDriveTaskRigidBody) : nullptr
    );
}

void RacerDriveTaskView::Update(float dt) const
{
    using UpdateFn = void(NFSMOD_THISCALL*)(void*, float);
    GameMemory::GetRebasedFunction<UpdateFn>(mw05::address::function::RacerDriveTaskUpdate)(m_task, dt);
}
} // namespace cpa::nfs
