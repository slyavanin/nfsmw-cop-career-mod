#include "weapon/weapon_system.hpp"
#include "game/game.hpp"
#include "ui/frontend/frontend_database.hpp"

namespace cpa
{
namespace
{
constexpr std::uint32_t LifetimeMs = 30000;

WeaponTier PlayerEquipmentTier()
{
    std::uint32_t key = 0;
    EquipmentCar car{};
    if (!nfs::FrontendDatabaseView::Get().GetUserProfile().ReadCurrentCar(key) ||
        !g_pGame->pEquipmentProfile->Capture(key, car)) return WeaponTier::None;
    return g_pGame->pEquipmentProfile->GetTier(car);
}
}

bool CWeaponSystem::ReadPlayerHud(WeaponHudState& result) const
{
    result = {};
    if (!m_available || !g_pGame->pWorld->IsAvailable() || !g_pGame->pPlayer->HasPoliceRole()) return false;
    const auto vehicle = g_pGame->pPlayer->GetSimable().GetVehicle();
    if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed()) return false;
    const auto source = g_pGame->pWorld->TrackVehicle(vehicle);
    if (!source.handle) return false;
    for (const auto& state : m_states)
    {
        if (state.source.handle != source.handle || state.source.generation != source.generation) continue;
        const auto& spec = GetSpikeStripTier(state.tier);
        result = {state.tier, state.remainingUses, spec.uses, state.cooldownRemaining, spec.cooldownMs, m_spikeStripAction};
        return state.tier != WeaponTier::None;
    }
    const auto tier = PlayerEquipmentTier();
    const auto& spec = GetSpikeStripTier(tier);
    result = {tier, spec.uses, spec.uses, 0, spec.cooldownMs, m_spikeStripAction};
    return tier != WeaponTier::None;
}

void CWeaponSystem::RegisterActions()
{
    m_available = nfs::SpikeStrip::IsAvailable();
    if (!m_available)
    {
        runtime::CPlatformSystem::LogMessage("spike strip weapon unavailable: native signature mismatch");
        return;
    }
    // G avoids the legacy 1..4 bindings forwarded to ReworkExtras.asi.
    m_spikeStripAction = g_pGame->pActions->RegisterPress(
        {"COPACTION_DEPLOY_SPIKE_STRIP", "Deploy spike strip", EInputKey::G, L"Сбросить полосу шипов"},
        this, &CWeaponSystem::OnDeploySpikeStrip);
    if (m_spikeStripAction == EAction::NULL_ACTION)
        runtime::CPlatformSystem::LogMessage("spike strip action registration failed");
}

void CWeaponSystem::OnDeploySpikeStrip(const ActionEvent& event)
{
    if (event.source.slot != 0 || !g_pGame->pPlayer->HasPoliceRole() ||
        !g_pGame->pWorld->IsAvailable() || g_pGame->pSound->IsGameAudioPaused()) return;
    m_requestedSource = g_pGame->pWorld->TrackVehicle(g_pGame->pPlayer->GetSimable().GetVehicle());
    m_actionSource = event.source;
    m_requestSerial = g_pGame->pActions->UpdateSerial();
}

void CWeaponSystem::OnActionsReset(const ActionSource& source)
{
    if (source.queueId == m_actionSource.queueId) m_requestedSource = {};
}

void CWeaponSystem::OnWorldGenerationChanged(std::uint32_t, std::uint32_t)
{
    // Native entity manager 6F5F80 destroys deployments with their old world.
    // This notification can arrive after that destruction; discard only.
    m_deployments = {};
    m_states = {};
    m_requestedSource = {};
    m_hasUpdateTime = false;
    m_wasPaused = false;
}

void CWeaponSystem::Update()
{
    const auto now = GetTickCount();
    const auto elapsed = m_hasUpdateTime ? now - m_lastUpdate : 0;
    m_lastUpdate = now;
    m_hasUpdateTime = true;
    if (!m_available || !g_pGame->pWorld->HasWorld())
    {
        m_requestedSource = {};
        return;
    }
    const bool paused = g_pGame->pSound->IsGameAudioPaused();
    // HUD callbacks can stop during pause/menu transitions. Do not charge an
    // unobserved interval (or the first frame after a pause) to weapon timers.
    const auto activeElapsed = !paused && !m_wasPaused && elapsed <= 250 ? elapsed : 0;
    m_wasPaused = paused;
    for (auto& state : m_states)
    {
        if (!state.source.handle) continue;
        if (!g_pGame->pWorld->ResolveVehicle(state.source).IsValid()) { state = {}; continue; }
        state.cooldownRemaining -= activeElapsed < state.cooldownRemaining ? activeElapsed : state.cooldownRemaining;
    }
    for (auto& deployment : m_deployments)
    {
        if (!deployment.strip.IsActive())
        {
            deployment = {};
            continue;
        }
        if (!paused)
        {
            const auto remaining = LifetimeMs - deployment.age;
            deployment.age += activeElapsed < remaining ? activeElapsed : remaining;
            if (deployment.age == LifetimeMs)
            {
                deployment.strip.Remove();
                deployment = {};
            }
        }
    }
    const auto requested = m_requestedSource;
    m_requestedSource = {};
    if (requested.handle && m_requestSerial == g_pGame->pActions->UpdateSerial())
    {
        const auto result = DeploySpikeStrip(requested);
        const char* message = "spike strip deployment unavailable";
        switch (result)
        {
        case WeaponUseResult::Deployed: message = "spike strip deployed behind player"; break;
        case WeaponUseResult::Cooldown: message = "spike strip recharging"; break;
        case WeaponUseResult::NotEquipped: message = "buy a spike strip in Equipment before deploying"; break;
        case WeaponUseResult::OutOfUses: message = "spike strip uses exhausted for this driving session"; break;
        case WeaponUseResult::DeploymentLimit: message = "spike strip deployment limit reached"; break;
        case WeaponUseResult::PlacementFailed: message = "spike strip placement failed: ground or native resource unavailable"; break;
        default: break;
        }
        runtime::CPlatformSystem::LogMessage(message);
    }
}

WeaponUseResult CWeaponSystem::DeploySpikeStrip(WorldVehicleRef source)
{
    if (!m_available || !g_pGame->pWorld->IsAvailable() || g_pGame->pSound->IsGameAudioPaused())
        return WeaponUseResult::Unavailable;
    const auto vehicle = g_pGame->pWorld->ResolveVehicle(source);
    if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed())
        return WeaponUseResult::InvalidSource;
    const auto player = g_pGame->pPlayer->GetSimable().GetVehicle();
    const bool isPlayer = vehicle.GetNativeObject() == player.GetNativeObject();
    if (isPlayer ? !g_pGame->pPlayer->HasPoliceRole() : !vehicle.IsPoliceVehicle())
        return WeaponUseResult::InvalidSource;
    auto* state = FindState(source);
    if (!state && isPlayer)
    {
        const auto tier = PlayerEquipmentTier();
        if (tier == WeaponTier::None) return WeaponUseResult::NotEquipped;
        state = AddState(source, tier);
    }
    if (!state || state->tier == WeaponTier::None) return WeaponUseResult::NotEquipped;
    if (!state->remainingUses) return WeaponUseResult::OutOfUses;
    if (state->cooldownRemaining) return WeaponUseResult::Cooldown;
    Deployment* free = nullptr;
    for (auto& deployment : m_deployments)
    {
        if (!deployment.strip.IsActive())
        {
            if (!free) free = &deployment;
            continue;
        }
    }
    if (!free) return WeaponUseResult::DeploymentLimit;
    const auto* position = vehicle.GetPosition();
    Vector3 heading{};
    if (!position || !vehicle.ComputeHeading(heading)) return WeaponUseResult::PlacementFailed;
    auto strip = nfs::SpikeStrip::CreateBehind(*position, heading);
    if (!strip.IsActive()) return WeaponUseResult::PlacementFailed;
    *free = {strip, source, 0};
    --state->remainingUses;
    state->cooldownRemaining = GetSpikeStripTier(state->tier).cooldownMs;
    return WeaponUseResult::Deployed;
}

CWeaponSystem::WeaponState* CWeaponSystem::FindState(WorldVehicleRef source)
{
    for (auto& state : m_states)
        if (state.source.handle == source.handle && state.source.generation == source.generation) return &state;
    return nullptr;
}

CWeaponSystem::WeaponState* CWeaponSystem::AddState(WorldVehicleRef source, WeaponTier tier)
{
    for (auto& state : m_states)
        if (!state.source.handle)
        {
            state = {source, tier, GetSpikeStripTier(tier).uses, 0};
            return &state;
        }
    return nullptr;
}

bool CWeaponSystem::EquipAI(WorldVehicleRef source, WeaponTier tier)
{
    if (tier < WeaponTier::Pro || tier > WeaponTier::Ultimate || FindState(source)) return false;
    const auto vehicle = g_pGame->pWorld->ResolveVehicle(source);
    if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed() || !vehicle.IsPoliceVehicle() ||
        vehicle.GetNativeObject() == g_pGame->pPlayer->GetSimable().GetVehicle().GetNativeObject()) return false;
    return AddState(source, tier) != nullptr;
}
} // namespace cpa
