#pragma once
#include "platform/mw05/types.hpp"
#include <cstdint>

namespace cpa::nfs
{
// Borrowed native rigid-body interface. Its full layout and C++ inheritance
// are unrecovered; this view must never be overlaid on native memory.
class IRigidBodyView final
{
public:
    explicit IRigidBodyView(void* body) : m_body(body) {}
    void* GetNativeObject() const { return m_body; }

    // Local transaction matching 0x68D014..0x68D03D: validate both setters,
    // then zero angular velocity before linear velocity. Does not set ForceStop.
    bool StopMotion() const;

private:
    void* m_body = nullptr;
};
// Mask access requires IsWritable(); ClearCache also requires the validated
// collision-filter entrypoints. Resolve again after a world transition.
class WColliderView final
{
public:
    explicit WColliderView(void* object = nullptr) : m_object(object) {}
    bool IsWritable() const;
    void* GetNativeObject() const { return m_object; }
    std::uint32_t GetExclusionMask() const;
    void SetExclusionMask(std::uint32_t mask) const;
    void ClearCache() const;
private:
    void* m_object;
};

// Primary RigidBody object, distinct from its IRigidBody interface at +48.
// Mask access requires a successful Find() in the current physics callback.
class RigidBodyView final
{
public:
    explicit RigidBodyView(void* object = nullptr) : m_object(object) {}
    static RigidBodyView Find(native::ISimable* simable);
    void* GetNativeObject() const { return m_object; }
    WColliderView GetWorldCollider() const;
    std::uint32_t GetExclusionMask() const;
    void SetExclusionMask(std::uint32_t mask) const;
private:
    void* m_object;
};
} // namespace cpa::nfs
