#pragma once
#include "platform/sdk.hpp"

#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>

namespace cpa::nfs
{
// A reversible, per-player lease on the native traffic barrier exclusion bit.
// Call on the gameplay thread; pass the current player, never a saved Simable.
class CPlayerBarrierFilter final
{
public:
    static bool IsSupported();
    // Apply also checks the executable profile; callers need not call IsSupported.
    bool Apply(const ISimable& currentPlayer);
    void Restore(const ISimable& currentPlayer);
    bool IsAppliedTo(const ISimable& currentPlayer) const;

private:
    struct BarrierLease
    {
        native::ISimable* player = nullptr;
        native::RigidBody* body = nullptr;
        native::WCollider* collider = nullptr;
        std::uint32_t bodyBit = 0;
        std::uint32_t colliderBit = 0;
    } m_lease;

    void CaptureLease(native::ISimable* player, native::RigidBody* body, native::WCollider* collider);
    static void ApplyExclusion(native::RigidBody* body, native::WCollider* collider);
};

// Installs only camera callsite adapters, leaving other world queries untouched.
// The callback is evaluated on the gameplay thread and must remain valid.
class CCameraBarrierFilter final
{
public:
    static bool Install(bool (*enabled)());
};
} // namespace cpa::nfs
