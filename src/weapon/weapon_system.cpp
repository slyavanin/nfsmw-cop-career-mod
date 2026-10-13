#include "weapon/weapon_system.hpp"
#include "game/game.hpp"
#include "ui/frontend/frontend_database.hpp"
#include <cstdio>

namespace cpa
{
namespace
{
WeaponTier GetPlayerEquipmentTier(EquipmentId id)
{
    std::uint32_t key = 0;
    EquipmentCar car{};
    if (!nfs::FrontendDatabaseView::Get().GetUserProfile().ReadCurrentCar(key) ||
        !g_pGame->pEquipmentProfile->Capture(key, car)) return WeaponTier::None;
    return g_pGame->pEquipmentProfile->GetTier(car, id);
}
}

bool CWeaponSystem::ReadPlayerHud(WeaponHudState& result) const
{
    result = {};
    if (!g_pGame->pWorld->IsAvailable() || !g_pGame->pPlayer->HasPoliceRole()) return false;
    const auto vehicle = g_pGame->pPlayer->GetSimable().GetVehicle();
    if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed()) return false;
    const auto source = g_pGame->pWorld->TrackVehicle(vehicle);
    if (!source.handle) return false;
    const auto read = [&](const Binding& binding)
    {
        const auto& equipment = *binding.equipment;
        for (const auto& state : m_states)
        {
            if (state.equipment != equipment.GetId() || state.source.handle != source.handle ||
                state.source.generation != source.generation) continue;
            const auto& spec = equipment.GetTier(state.tier);
            result = {state.tier, state.remainingUses, spec.uses, state.cooldownRemaining,
                spec.cooldownMs, binding.action, equipment.GetId()};
            return state.tier != WeaponTier::None;
        }
        const auto tier = GetPlayerEquipmentTier(equipment.GetId());
        const auto& spec = equipment.GetTier(tier);
        result = {tier, spec.uses, spec.uses, 0, spec.cooldownMs, binding.action, equipment.GetId()};
        return tier != WeaponTier::None;
    };
    // Keep the compact HUD: show the last requested type, or the first equipped.
    for (const auto& binding : m_bindings)
        if (binding.equipment->GetId() == m_hudEquipment && read(binding)) return true;
    for (const auto& binding : m_bindings) if (read(binding)) return true;
    return false;
}

void CWeaponSystem::RegisterActions()
{
    if (m_registered || !IsEquipmentCatalogValid()) return;
    m_registered = true;
    for (auto* equipment : GetEquipmentCatalog())
    {
        if (!equipment->IsAvailable()) continue;
        const auto name = equipment->GetName();
        const auto action = g_pGame->pActions->RegisterPress(
            {equipment->GetActionName(), name.english, equipment->GetKey(), name.russian}, this, &CWeaponSystem::OnDeploy);
        if (action != EAction::NULL_ACTION) m_bindings.push_back({equipment, action});
        else runtime::CPlatformSystem::LogMessage("equipment action registration failed");
    }
}

void CWeaponSystem::OnDeploy(const ActionEvent& event)
{
    if (event.source.slot != 0 || !g_pGame->pPlayer->HasPoliceRole() ||
        !g_pGame->pWorld->IsAvailable() || g_pGame->pSound->IsGameAudioPaused()) return;
    for (auto& binding : m_bindings)
        if (binding.action == event.action)
        {
            binding.requestedSource = g_pGame->pWorld->TrackVehicle(g_pGame->pPlayer->GetSimable().GetVehicle());
            binding.actionSource = event.source;
            binding.requestSerial = g_pGame->pActions->UpdateSerial();
            m_hudEquipment = binding.equipment->GetId();
            return;
        }
}

void CWeaponSystem::OnActionsReset(const ActionSource& source)
{
    for (auto& binding : m_bindings)
        if (source.queueId == binding.actionSource.queueId) binding.requestedSource = {};
}

void CWeaponSystem::OnWorldGenerationChanged(std::uint32_t, std::uint32_t)
{
    for (auto* equipment : GetEquipmentCatalog()) if (equipment) equipment->ResetWorld();
    m_states = {};
    for (auto& binding : m_bindings) binding.requestedSource = {};
    m_hudEquipment = 0;
    m_hasUpdateTime = false;
    m_wasPaused = false;
}

void CWeaponSystem::Update()
{
    if (!m_registered) return;
    const auto now = GetTickCount();
    const auto elapsed = m_hasUpdateTime ? now - m_lastUpdate : 0;
    m_lastUpdate = now;
    m_hasUpdateTime = true;
    if (!g_pGame->pWorld->HasWorld())
    {
        for (auto& binding : m_bindings) binding.requestedSource = {};
        return;
    }
    const bool paused = g_pGame->pSound->IsGameAudioPaused();
    const auto activeElapsed = !paused && !m_wasPaused && elapsed <= 250 ? elapsed : 0;
    m_wasPaused = paused;
    for (auto& state : m_states)
    {
        if (!state.source.handle) continue;
        if (!g_pGame->pWorld->ResolveVehicle(state.source).IsValid()) { state = {}; continue; }
        state.cooldownRemaining -= activeElapsed < state.cooldownRemaining ? activeElapsed : state.cooldownRemaining;
    }
    for (auto* equipment : GetEquipmentCatalog())
        if (equipment->IsAvailable()) equipment->Update(activeElapsed);
    for (auto& binding : m_bindings)
    {
        const auto requested = binding.requestedSource;
        binding.requestedSource = {};
        if (requested.handle && binding.requestSerial == g_pGame->pActions->UpdateSerial())
        {
            const auto result = Deploy(requested, binding.equipment->GetId());
            const char* reason = "deployment unavailable";
            switch (result)
            {
            case WeaponUseResult::Deployed: reason = "deployed"; break;
            case WeaponUseResult::InvalidSource: reason = "invalid source vehicle"; break;
            case WeaponUseResult::NotEquipped: reason = "not equipped"; break;
            case WeaponUseResult::OutOfUses: reason = "uses exhausted for this driving session"; break;
            case WeaponUseResult::Cooldown: reason = "recharging"; break;
            case WeaponUseResult::DeploymentLimit: reason = "deployment limit reached"; break;
            case WeaponUseResult::PlacementFailed: reason = "placement failed"; break;
            default: break;
            }
            char message[256]{};
            std::snprintf(message, sizeof(message), "%s: %s", binding.equipment->GetName().english, reason);
            runtime::CPlatformSystem::LogMessage(message);
        }
    }
}

WeaponUseResult CWeaponSystem::Deploy(WorldVehicleRef source, EquipmentId id)
{
    auto* equipment = FindEquipment(id);
    if (!equipment || !equipment->IsAvailable() || !g_pGame->pWorld->IsAvailable() || g_pGame->pSound->IsGameAudioPaused())
        return WeaponUseResult::Unavailable;
    const auto vehicle = g_pGame->pWorld->ResolveVehicle(source);
    if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed()) return WeaponUseResult::InvalidSource;
    const auto player = g_pGame->pPlayer->GetSimable().GetVehicle();
    const bool isPlayer = vehicle.GetNativeObject() == player.GetNativeObject();
    if (isPlayer ? !g_pGame->pPlayer->HasPoliceRole() : !vehicle.IsPoliceVehicle()) return WeaponUseResult::InvalidSource;
    auto* state = FindState(source, id);
    if (!state && isPlayer)
    {
        const auto tier = GetPlayerEquipmentTier(id);
        if (tier == WeaponTier::None) return WeaponUseResult::NotEquipped;
        state = AddState(source, *equipment, tier);
    }
    if (!state || state->tier == WeaponTier::None) return WeaponUseResult::NotEquipped;
    if (!state->remainingUses) return WeaponUseResult::OutOfUses;
    if (state->cooldownRemaining) return WeaponUseResult::Cooldown;
    const auto result = equipment->Deploy(source, state->tier);
    if (result == WeaponUseResult::Deployed)
    {
        --state->remainingUses;
        state->cooldownRemaining = equipment->GetTier(state->tier).cooldownMs;
    }
    return result;
}

CWeaponSystem::WeaponState* CWeaponSystem::FindState(WorldVehicleRef source, EquipmentId id)
{
    for (auto& state : m_states)
        if (state.equipment == id && state.source.handle == source.handle && state.source.generation == source.generation) return &state;
    return nullptr;
}

CWeaponSystem::WeaponState* CWeaponSystem::AddState(WorldVehicleRef source, const Equipment& equipment, WeaponTier tier)
{
    for (auto& state : m_states)
        if (!state.source.handle)
        {
            state = {source, equipment.GetId(), tier, equipment.GetTier(tier).uses, 0};
            return &state;
        }
    return nullptr;
}

bool CWeaponSystem::EquipAI(WorldVehicleRef source, EquipmentId id, WeaponTier tier)
{
    const auto* equipment = FindEquipment(id);
    if (!equipment || !equipment->IsAvailable() || tier < WeaponTier::Pro || tier > WeaponTier::Ultimate || FindState(source, id)) return false;
    const auto vehicle = g_pGame->pWorld->ResolveVehicle(source);
    if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed() || !vehicle.IsPoliceVehicle() ||
        vehicle.GetNativeObject() == g_pGame->pPlayer->GetSimable().GetVehicle().GetNativeObject()) return false;
    return AddState(source, *equipment, tier) != nullptr;
}
} // namespace cpa
