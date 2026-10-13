#pragma once
#include "action/action_listener.hpp"
#include "world/world_listener.hpp"
#include "world/world_vehicle_ref.hpp"
#include "weapon/weapon_catalog.hpp"
#include <array>
#include <vector>

namespace cpa
{
struct WeaponHudState
{
    WeaponTier tier = WeaponTier::None;
    std::uint32_t remainingUses = 0, maximumUses = 0;
    std::uint32_t cooldownRemainingMs = 0, cooldownDurationMs = 0;
    EAction action = EAction::NULL_ACTION;
    EquipmentId equipment = 0;
};

class CWeaponSystem final : public IActionListener, public IWorldListener
{
public:
    void RegisterActions();
    void Update();
    std::size_t ReadPlayerHud(std::array<WeaponHudState, EquipmentSlotCount>& result) const;
    WeaponUseResult Deploy(WorldVehicleRef source, EquipmentId equipment);
    bool EquipAI(WorldVehicleRef source, EquipmentId equipment, WeaponTier tier);
    void OnActionsReset(const ActionSource& source) override;
    void OnWorldGenerationChanged(std::uint32_t previous, std::uint32_t current) override;
private:
    struct WeaponState
    {
        WorldVehicleRef source{};
        EquipmentId equipment = 0;
        WeaponTier tier = WeaponTier::None;
        std::uint32_t remainingUses = 0, cooldownRemaining = 0;
    };
    struct Binding
    {
        Equipment* equipment;
        EAction action;
        WorldVehicleRef requestedSource{};
        ActionSource actionSource{};
        std::uint64_t requestSerial = 0;
    };
    WeaponState* FindState(WorldVehicleRef source, EquipmentId equipment);
    WeaponState* AddState(WorldVehicleRef source, const Equipment& equipment, WeaponTier tier);
    void OnDeploy(const ActionEvent& event);
    std::array<WeaponState, 64 * EquipmentSlotCount> m_states{};
    std::vector<Binding> m_bindings;
    std::uint32_t m_lastUpdate = 0;
    bool m_hasUpdateTime = false, m_wasPaused = false, m_registered = false;
};
} // namespace cpa
