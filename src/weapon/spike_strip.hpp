#pragma once

#include "core/vector3.hpp"

namespace cpa::nfs
{
// Borrowed world-owned deployment. Forget on generation change; never destroy
// it from a C++ destructor after the native world has already gone away.
class SpikeStrip final
{
public:
    SpikeStrip() = default;
    static bool IsAvailable();
    static SpikeStrip CreateBehind(const Vector3& position, const Vector3& heading);
    bool IsActive() const;
    bool FindAvoidanceTarget(const Vector3& position, const Vector3& heading, float speed,
        const Vector3& destination, Vector3& target, float& distance) const;
    void Remove();

private:
    explicit SpikeStrip(void* object) : m_object(object) {}
    void* m_object = nullptr;
    Vector3 m_position{}, m_right{}, m_forward{};
    float m_halfWidth = 0.0f;
};
} // namespace cpa::nfs
