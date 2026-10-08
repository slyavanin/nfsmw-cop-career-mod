#include "race/racer_drive_task.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
bool RacerDriveTaskView::IsValid() const
{
    return GameMemory::IsReadable(m_task, game::layout::RacerDriveTaskReadableSize);
}

native::IVehicle* RacerDriveTaskView::GetVehicle() const
{
    // 0x418DF0 stores the vehicle interface at task +0x3C.
    return IsValid() ? game::GetField<native::IVehicle*>(m_task, game::layout::RacerDriveTaskVehicle) : nullptr;
}

IRigidBodyView RacerDriveTaskView::GetRigidBody() const
{
    // 0x42EEAC stores the result of Simable::GetRigidBody at task +0x48.
    return IRigidBodyView(
        IsValid() ? game::GetField<native::IRigidBody*>(m_task, game::layout::RacerDriveTaskRigidBody) : nullptr
    );
}

void RacerDriveTaskView::Update(float dt) const
{
    using UpdateFn = void(CPA_THISCALL*)(void*, float);
    GameMemory::GetRebasedFunction<UpdateFn>(game::address::function::RacerDriveTaskUpdate)(m_task, dt);
}
} // namespace cpa::nfs
