#pragma once
#include "physics/rigid_body.hpp"
namespace cpa::nfs
{
// Identity is only known at CorrectCameraCollision's callsite; do not cast
// this object to CameraAI or retain it beyond the camera update.
class CameraCollisionView final
{
public:
    explicit CameraCollisionView(
    void* object) :
        m_object(object)
    {
    }
    WColliderView GetWorldCollider() const;
    // Entry point validated by collision hook installation.
    bool Correct(void* position, void* target) const;

private:
    void* m_object;
};
} // namespace cpa::nfs
