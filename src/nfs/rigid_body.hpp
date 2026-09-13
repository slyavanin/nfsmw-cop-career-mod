#pragma once

namespace cpa::nfs
{
// Borrowed native rigid-body interface. Its full layout and C++ inheritance
// are unrecovered; this view must never be overlaid on native memory.
class RigidBodyView final
{
public:
    explicit RigidBodyView(void* body) : m_body(body) {}
    void* GetNativeObject() const { return m_body; }

    // Local transaction matching 0x68D014..0x68D03D: validate both setters,
    // then zero angular velocity before linear velocity. Does not set ForceStop.
    bool StopMotion() const;

private:
    void* m_body = nullptr;
};
} // namespace cpa::nfs
