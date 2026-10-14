#pragma once
#include "weapon/weapon_catalog.hpp"
#include "pursuit/roadblock_request.hpp"

namespace cpa
{
class RoadblockEquipment final : public Equipment
{
public:
    static constexpr EquipmentId Id = 2;
    RoadblockEquipment();
    bool IsAvailable() const override;
    WeaponUseResult Deploy(WorldVehicleRef source, WeaponTier tier) override;
    WeaponUseResult PollDeployment(WorldVehicleRef source, std::uint32_t elapsedMs) override;
    EquipmentDeploymentStatus ReadDeploymentStatus() const override;
    void ResetWorld() override;
};
}
