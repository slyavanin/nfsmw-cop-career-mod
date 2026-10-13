#include "weapon/spike_strip_equipment.hpp"
#include "game/game.hpp"
#include "core/string_hash.hpp"

namespace cpa
{
SpikeStripEquipment::SpikeStripEquipment()
    : Equipment(Id, {"Spike strip", L"Полоса с шипами"}, {"SPIKES", L"ШИПЫ"},
        {"DEPLOY", L"СБРОСИТЬ"}, "COPACTION_DEPLOY_SPIKE_STRIP", EInputKey::G,
        {{{0, 0, 0}, {2500, 3, 10000}, {5000, 5, 6000}, {10000, 8, 3000}}}, 0x6E0CA66C,
        {nfs::StringHash::Calculate("COPPLAYER_WEAPON_BELT"),
         nfs::StringHash::Calculate("COPPLAYER_WEAPON_SPIKE_0"),
         nfs::StringHash::Calculate("COPPLAYER_WEAPON_SPIKE_1"),
         nfs::StringHash::Calculate("COPPLAYER_WEAPON_SPIKE_2"),
         nfs::StringHash::Calculate("COPPLAYER_WEAPON_SPIKE_3"),
         nfs::StringHash::Calculate("COPPLAYER_WEAPON_SPIKE_4")}) {}

bool SpikeStripEquipment::IsAvailable() const { return nfs::SpikeStrip::IsAvailable(); }

WeaponUseResult SpikeStripEquipment::Deploy(WorldVehicleRef source, WeaponTier)
{
    Deployment* free = nullptr;
    for (auto& deployment : m_deployments)
        if (!deployment.strip.IsActive()) { free = &deployment; break; }
    if (!free) return WeaponUseResult::DeploymentLimit;
    const auto vehicle = g_pGame->pWorld->ResolveVehicle(source);
    const auto* position = vehicle.GetPosition();
    Vector3 heading{};
    if (!position || !vehicle.ComputeHeading(heading)) return WeaponUseResult::PlacementFailed;
    auto strip = nfs::SpikeStrip::CreateBehind(*position, heading);
    if (!strip.IsActive()) return WeaponUseResult::PlacementFailed;
    *free = {strip, 0};
    return WeaponUseResult::Deployed;
}

void SpikeStripEquipment::Update(std::uint32_t elapsedMs)
{
    constexpr std::uint32_t LifetimeMs = 30000;
    for (auto& deployment : m_deployments)
    {
        if (!deployment.strip.IsActive()) { deployment = {}; continue; }
        const auto remaining = LifetimeMs - deployment.age;
        deployment.age += elapsedMs < remaining ? elapsedMs : remaining;
        if (deployment.age == LifetimeMs) { deployment.strip.Remove(); deployment = {}; }
    }
}

void SpikeStripEquipment::ResetWorld()
{
    // Old native deployments are already world-owned/destroyed; forget only.
    m_deployments = {};
}
} // namespace cpa
