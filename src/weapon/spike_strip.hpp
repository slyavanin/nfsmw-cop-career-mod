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
    void Remove();

private:
    explicit SpikeStrip(void* object) : m_object(object) {}
    void* m_object = nullptr;
};
} // namespace cpa::nfs
