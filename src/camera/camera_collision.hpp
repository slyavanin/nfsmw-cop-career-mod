#pragma once
#include "platform/mw05/types.hpp"
#include "physics/rigid_body.hpp"
namespace cpa::nfs
{
// Identity is only known at CorrectCameraCollision's callsite; do not cast
// this object to CameraAI or retain it beyond the camera update.
class CameraCollisionView final
{
public:
    explicit CameraCollisionView(
    native::CameraCollision* object) :
        m_object(object)
    {
    }
    WColliderView GetWorldCollider() const;
    // Entry point validated by collision hook installation.
    bool Correct(native::CameraVector* position, native::CameraVector* target) const;

private:
    native::CameraCollision* m_object;
};
} // namespace cpa::nfs
