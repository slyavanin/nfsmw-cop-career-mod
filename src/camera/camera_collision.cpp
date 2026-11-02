#include "camera/camera_collision.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
WColliderView CameraCollisionView::GetWorldCollider() const
{
    return WColliderView(
        GameMemory::IsReadable(m_object, mw05::layout::CameraWorldCollider + sizeof(void*))
            ? mw05::GetField<native::WCollider*>(m_object, mw05::layout::CameraWorldCollider)
            : nullptr
    );
}

bool CameraCollisionView::Correct(native::CameraVector* position, native::CameraVector* target) const
{
    using Correct = bool(NFSMOD_THISCALL*)(native::CameraCollision*, native::CameraVector*, native::CameraVector*);
    return GameMemory::GetRebasedFunction<Correct>(mw05::address::function::CorrectCameraCollision)(
        m_object,
        position,
        target
    );
}
} // namespace cpa::nfs
