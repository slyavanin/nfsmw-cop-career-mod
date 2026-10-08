#include "camera/camera_collision.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
WColliderView CameraCollisionView::GetWorldCollider() const
{
    return WColliderView(
        GameMemory::IsReadable(m_object, game::layout::CameraWorldCollider + sizeof(void*))
            ? game::GetField<native::WCollider*>(m_object, game::layout::CameraWorldCollider)
            : nullptr
    );
}

bool CameraCollisionView::Correct(native::CameraVector* position, native::CameraVector* target) const
{
    using Correct = bool(CPA_THISCALL*)(native::CameraCollision*, native::CameraVector*, native::CameraVector*);
    return GameMemory::GetRebasedFunction<Correct>(game::address::function::CorrectCameraCollision)(
        m_object,
        position,
        target
    );
}
} // namespace cpa::nfs
