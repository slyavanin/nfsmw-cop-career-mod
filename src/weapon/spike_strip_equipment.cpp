#include "weapon/spike_strip_equipment.hpp"
#include "game/game.hpp"

namespace cpa
{
SpikeStripEquipment::SpikeStripEquipment()
    : Equipment(Id, {"Spike strip", L"Полоса с шипами"}, {"SPIKES", L"ШИПЫ"},
        {"DEPLOY", L"СБРОСИТЬ"},
        {{{0, 0, 0}, {2500, 3, 10000}, {5000, 5, 6000}, {10000, 8, 3000}}}, 0x6E0CA66C,
        {"SPIKES_ICON"}) {}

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
    const auto player = g_pGame->pWorld->TrackVehicle(g_pGame->pPlayer->GetSimable().GetVehicle());
    if (source.handle == player.handle && source.generation == player.generation)
    {
        auto& radio = g_pGame->pSound->GetRadio();
        radio.QueueReport(nfs::PoliceSpeechEvent::SpikeStripDeployed, radio.GetContextPursuit(), GetTickCount());
    }
    return WeaponUseResult::Deployed;
}

bool SpikeStripEquipment::FindAvoidanceTarget(const Vector3& position, const Vector3& heading, float speed,
    const Vector3& destination, Vector3& target) const
{
    bool found = false;
    float nearest = 0.0f;
    for (const auto& deployment : m_deployments)
    {
        Vector3 candidate{};
        float distance = 0.0f;
        if (deployment.strip.FindAvoidanceTarget(position, heading, speed, destination, candidate, distance)
            && (!found || distance < nearest))
        {
            target = candidate;
            nearest = distance;
            found = true;
        }
    }
    return found;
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
