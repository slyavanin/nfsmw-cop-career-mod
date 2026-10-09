#pragma once

#include "action/action_listener.hpp"
#include "world/world_listener.hpp"
#include "world/world_vehicle_ref.hpp"
#include "weapon/spike_strip.hpp"
#include "weapon/weapon_catalog.hpp"

#include <array>

namespace cpa
{
enum class WeaponUseResult { Deployed, Unavailable, InvalidSource, NotEquipped, OutOfUses, Cooldown, DeploymentLimit, PlacementFailed };

struct WeaponHudState
{
    WeaponTier tier = WeaponTier::None;
    std::uint32_t remainingUses = 0;
    std::uint32_t maximumUses = 0;
    std::uint32_t cooldownRemainingMs = 0;
    std::uint32_t cooldownDurationMs = 0;
    EAction action = EAction::NULL_ACTION;
};

class CWeaponSystem final : public IActionListener, public IWorldListener
{
public:
    void RegisterActions();
    void Update();
    // Read-only presentation snapshot; opening the HUD cannot refill ammunition.
    bool ReadPlayerHud(WeaponHudState& result) const;
    // Gameplay-thread operation shared by player input and future AI decisions.
    WeaponUseResult DeploySpikeStrip(WorldVehicleRef source);
    // Assign once when spawning an AI car; repeated requests cannot refill ammo.
    bool EquipAI(WorldVehicleRef source, WeaponTier tier);
    void OnActionsReset(const ActionSource& source) override;
    void OnWorldGenerationChanged(std::uint32_t previous, std::uint32_t current) override;

private:
    struct WeaponState
    {
        WorldVehicleRef source{};
        WeaponTier tier = WeaponTier::None;
        std::uint32_t remainingUses = 0;
        std::uint32_t cooldownRemaining = 0;
    };
    WeaponState* FindState(WorldVehicleRef source);
    WeaponState* AddState(WorldVehicleRef source, WeaponTier tier);
    // Refilled when a new world/vehicle session starts, never when a strip dies.
    std::array<WeaponState, 64> m_states{};
    struct Deployment
    {
        nfs::SpikeStrip strip;
        WorldVehicleRef source{};
        std::uint32_t age = 0;
    };
    void OnDeploySpikeStrip(const ActionEvent& event);
    std::array<Deployment, 32> m_deployments{};
    EAction m_spikeStripAction = EAction::NULL_ACTION;
    WorldVehicleRef m_requestedSource{};
    ActionSource m_actionSource{};
    std::uint64_t m_requestSerial = 0;
    std::uint32_t m_lastUpdate = 0;
    bool m_hasUpdateTime = false;
    bool m_wasPaused = false;
    bool m_available = false;
};
} // namespace cpa
