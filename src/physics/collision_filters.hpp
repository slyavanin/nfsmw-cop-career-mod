#pragma once
#include "platform/mw05/types.hpp"

#include "vehicle/vehicle.hpp"

namespace cpa::nfs
{
// A reversible, per-player lease on the native traffic barrier exclusion bit.
// Call on the gameplay thread; pass the current player, never a saved Simable.
class CPlayerBarrierFilter final
{
public:
    static bool IsSupported();
    // Apply also checks the executable profile; callers need not call IsSupported.
    bool Apply(const ISimableView& currentPlayer);
    void Restore(const ISimableView& currentPlayer);
    bool IsAppliedTo(const ISimableView& currentPlayer) const;

private:
    native::ISimable* m_player = nullptr;
    native::RigidBody* m_body = nullptr;
    native::WCollider* m_collider = nullptr;
    std::uint32_t m_bodyBit = 0;
    std::uint32_t m_colliderBit = 0;
};

// Installs only camera callsite adapters, leaving other world queries untouched.
// The callback is evaluated on the gameplay thread and must remain valid.
class CCameraBarrierFilter final
{
public:
    static bool Install(bool (*enabled)());
};
} // namespace cpa::nfs
