#pragma once

#include "core/vector3.hpp"

namespace game
{
// Recovered identities only. Native layout, inheritance and ownership stay opaque.
struct CameraAI;
struct TrackCopCameraMover;
}

namespace cpa::nfs
{
// Borrow for the current synchronous operation; resolve again after loading.
class CameraAIView final
{
public:
    explicit CameraAIView(game::CameraAI* object = nullptr) :
        m_object(object)
    {
    }

    static CameraAIView GetPlayer();
    bool IsValid() const;
    bool IsImpactActive() const;
    bool IsTrackCopActive() const;
    // Includes the native cinematic, replay and camera-override gates.
    bool CanBeginImpact() const;
    bool BeginImpact() const;

private:
    game::CameraAI* m_object = nullptr;
};

class TrackCopCameraMoverView final
{
public:
    explicit TrackCopCameraMoverView(game::TrackCopCameraMover* object) :
        m_object(object)
    {
    }

    bool FindCopPosition(Vector3* position) const;
    // Conversion used by this mover, not by physics/world collision queries.
    static Vector3 ConvertWorldToCameraPosition(const Vector3& position);

private:
    game::TrackCopCameraMover* m_object;
};

// Partial view of the singleton used by ENISScreenFlash; class layout unknown.
class ScreenEffectsView final
{
public:
    static ScreenEffectsView Get();
    bool Flash(float seconds) const;

private:
    void* m_object = nullptr;
};
} // namespace cpa::nfs
