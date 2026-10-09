#pragma once

#include "action/action_listener.hpp"
#include "world/world_listener.hpp"
#include "world/world_vehicle_ref.hpp"
#include "weapon/spike_strip.hpp"

#include <array>

namespace cpa
{
enum class WeaponUseResult { Deployed, Unavailable, InvalidSource, Cooldown, DeploymentLimit, PlacementFailed };

class CWeaponSystem final : public IActionListener, public IWorldListener
{
public:
    void RegisterActions();
    void Update();
    // Gameplay-thread operation shared by player input and future AI decisions.
    WeaponUseResult DeploySpikeStrip(WorldVehicleRef source);
    void OnActionsReset(const ActionSource& source) override;
    void OnWorldGenerationChanged(std::uint32_t previous, std::uint32_t current) override;

private:
    struct Deployment
    {
        nfs::SpikeStrip strip;
        WorldVehicleRef source{};
        std::uint32_t age = 0;
    };
    void OnDeploySpikeStrip(const ActionEvent& event);
    std::array<Deployment, 3> m_deployments{};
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
