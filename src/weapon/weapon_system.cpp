#include "platform/sdk.hpp"
#include "weapon/weapon_system.hpp"
#include "platform/logger.hpp"
#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/FrontendDatabase.h>
#include <cstdio>

namespace cpa
{
namespace
{
WeaponTier GetPlayerEquipmentTier(EquipmentId id)
{
    std::uint32_t key = 0;
    EquipmentCar car{};
    if (!nfs::FrontendDatabase::Get().GetUserProfile().ReadCurrentCar(key) ||
        !g_pGame->pEquipmentProfile->Capture(key, car)) return WeaponTier::None;
    return g_pGame->pEquipmentProfile->GetTier(car, id);
}
}

std::size_t CWeaponSystem::ReadPlayerHud(std::array<WeaponHudState, EquipmentSlotCount>& result) const
{
    result = {};
    if (!g_pGame->pWorld->IsAvailable() || !g_pGame->pPlayer->HasPoliceRole()) return 0;
    const auto vehicle = g_pGame->pPlayer->GetSimable().GetVehicle();
    if (!vehicle.IsValid() || !vehicle.IsActive() || vehicle.IsDestroyed()) return 0;
    const auto source = g_pGame->pWorld->TrackVehicle(vehicle);
    if (!source.handle) return 0;
    const auto read = [&](const Equipment& equipment, EAction action, WeaponHudState& item)
    {
        for (const auto& state : m_states)
        {
            if (state.equipment != equipment.GetId() || state.source.handle != source.handle ||
                state.source.generation != source.generation) continue;
            const auto& spec = equipment.GetTier(state.tier);
            item = {state.tier, state.remainingUses, spec.uses, state.cooldownRemaining,
                spec.cooldownMs, action, equipment.GetId(), state.pending,
                state.feedbackRemaining ? state.feedback : WeaponUseResult::Unavailable};
            if (state.pending) item.deployment = equipment.ReadDeploymentStatus();
            return state.tier != WeaponTier::None;
        }
        const auto tier = GetPlayerEquipmentTier(equipment.GetId());
        const auto& spec = equipment.GetTier(tier);
        item = {tier, spec.uses, spec.uses, 0, spec.cooldownMs, action, equipment.GetId()};
        return tier != WeaponTier::None;
    };
    // Stable catalog order: using an item never swaps the HUD cards.
    std::size_t count = 0;
    for (const auto* equipment : GetEquipmentCatalog())
    {
        WeaponHudState item;
        if (!read(*equipment, m_bindings[count].action, item)) continue;
        result[count++] = item;
        if (count == result.size()) break;
    }
    return count;
}

void CWeaponSystem::RegisterActions()
{
    if (m_registered || !IsEquipmentCatalogValid()) return;
    m_registered = true;
    const std::array<PressActionDefinition, EquipmentSlotCount> definitions{{
        {"COPACTION_ACTIVATE_EQUIPMENT_1", "Activate equipment 1", EInputKey::Digit1, L"Активировать оснащение 1"},
        {"COPACTION_ACTIVATE_EQUIPMENT_2", "Activate equipment 2", EInputKey::Digit2, L"Активировать оснащение 2"}
    }};
    for (std::size_t slot = 0; slot < m_bindings.size(); ++slot)
    {
        m_bindings[slot].action = g_pGame->pActions->RegisterPress(definitions[slot], this, &CWeaponSystem::OnDeploy);
        if (m_bindings[slot].action == EAction::NULL_ACTION)
            NFSLogError("equipment slot action registration failed");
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
        if (state.pending)
        {
            if (paused) continue;
            auto* equipment = FindEquipment(state.equipment);
            const auto result = equipment ? equipment->PollDeployment(state.source, activeElapsed) : WeaponUseResult::Unavailable;
            if (result == WeaponUseResult::Pending) continue;
            state.pending = false;
            if (result == WeaponUseResult::Deployed)
            {
                --state.remainingUses;
                state.cooldownRemaining = equipment->GetTier(state.tier).cooldownMs;
                state.feedback = result;
                state.feedbackRemaining = 2000;
            }
            else
            {
                state.feedback = result;
                state.feedbackRemaining = 5000;
            }
        }
        if (!g_pGame->pWorld->ResolveVehicle(state.source).IsValid()) { state = {}; continue; }
        state.feedbackRemaining -= activeElapsed < state.feedbackRemaining ? activeElapsed : state.feedbackRemaining;
        state.cooldownRemaining -= activeElapsed < state.cooldownRemaining ? activeElapsed : state.cooldownRemaining;
    }
    for (auto* equipment : GetEquipmentCatalog())
        if (equipment->IsAvailable()) equipment->Update(activeElapsed);
    std::array<WeaponHudState, EquipmentSlotCount> slots{};
    const auto count = ReadPlayerHud(slots);
    const auto playerSource = g_pGame->pWorld->TrackVehicle(g_pGame->pPlayer->GetSimable().GetVehicle());
    for (std::size_t slot = 0; slot < m_bindings.size(); ++slot)
    {
        auto& binding = m_bindings[slot];
        const auto requested = binding.requestedSource;
        binding.requestedSource = {};
        if (slot < count && requested.handle && requested.handle == playerSource.handle &&
            requested.generation == playerSource.generation && binding.requestSerial == g_pGame->pActions->UpdateSerial())
        {
            const auto* equipment = FindEquipment(slots[slot].equipment);
            if (!equipment) continue;
            const auto result = Deploy(requested, equipment->GetId());
            const char* reason = "deployment unavailable";
            switch (result)
            {
            case WeaponUseResult::Deployed: reason = "deployed"; break;
            case WeaponUseResult::Pending: reason = "request pending"; break;
            case WeaponUseResult::NoTarget: reason = "no active pursuit target"; break;
            case WeaponUseResult::InvalidSource: reason = "invalid source vehicle"; break;
            case WeaponUseResult::NotEquipped: reason = "not equipped"; break;
            case WeaponUseResult::OutOfUses: reason = "uses exhausted for this driving session"; break;
            case WeaponUseResult::Cooldown: reason = "recharging"; break;
            case WeaponUseResult::DeploymentLimit: reason = "deployment limit reached"; break;
            case WeaponUseResult::AlreadyActive: reason = "roadblock already active"; break;
            case WeaponUseResult::PlacementFailed: reason = "placement failed"; break;
            case WeaponUseResult::Cancelled: reason = "request cancelled"; break;
            case WeaponUseResult::NoResources: reason = "police capacity unavailable"; break;
            default: break;
            }
            char message[256]{};
            std::snprintf(message, sizeof(message), "%s: %s", equipment->GetName().english, reason);
            NFSLog(message);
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
    if (state->pending) return WeaponUseResult::Pending;
    if (!state->remainingUses) return WeaponUseResult::OutOfUses;
    if (state->cooldownRemaining) return WeaponUseResult::Cooldown;
    const auto result = equipment->Deploy(source, state->tier);
    state->pending = result == WeaponUseResult::Pending;
    state->feedback = result;
    state->feedbackRemaining = (result == WeaponUseResult::Deployed || state->pending) ? 0 : 3000;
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
    std::size_t installed = 0;
    for (const auto& state : m_states)
        if (state.source.handle == source.handle && state.source.generation == source.generation) ++installed;
    if (installed >= EquipmentSlotCount) return nullptr;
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
