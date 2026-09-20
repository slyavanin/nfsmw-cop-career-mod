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
    ? game::Field<void*>(m_object, game::layout::CameraWorldCollider)
    : nullptr);
}
bool CameraCollisionView::Correct(
void* position, void* target) const
{
    using Correct = bool(CPA_THISCALL*)(void*, void*, void*);
    return GameMemory::RebasedFunction<Correct>(game::address::function::CorrectCameraCollision)(
    m_object, position, target);
}
} // namespace cpa::nfs
