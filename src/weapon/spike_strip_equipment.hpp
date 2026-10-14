#pragma once
#include "weapon/weapon_catalog.hpp"
#include "weapon/spike_strip.hpp"

namespace cpa
{
class SpikeStripEquipment final : public Equipment
{
public:
    static constexpr EquipmentId Id = 1; // Version-1 profiles migrate to this ID.
    SpikeStripEquipment();
    bool IsAvailable() const override;
    WeaponUseResult Deploy(WorldVehicleRef source, WeaponTier tier) override;
    void Update(std::uint32_t elapsedMs) override;
    void ResetWorld() override;
    bool FindAvoidanceTarget(const Vector3& position, const Vector3& heading, float speed,
        const Vector3& destination, Vector3& target) const;
private:
    struct Deployment
    {
        nfs::SpikeStrip strip;
        std::uint32_t age = 0;
    };
    std::array<Deployment, 32> m_deployments{};
};
} // namespace cpa
