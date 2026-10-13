#include "weapon/weapon_catalog.hpp"
#include "weapon/spike_strip_equipment.hpp"
#include <cstdio>
#include <cwchar>
#include <set>

namespace cpa
{
const std::vector<Equipment*>& GetEquipmentCatalog()
{
    // Register each new type here once. Shop, saves, input and gameplay consume
    // this list; no per-type branches are needed in those systems.
    static SpikeStripEquipment spikeStrip;
    static const std::vector<Equipment*> catalog{&spikeStrip};
    return catalog;
}

Equipment* FindEquipment(EquipmentId id)
{
    for (auto* equipment : GetEquipmentCatalog()) if (equipment && equipment->GetId() == id) return equipment;
    return nullptr;
}

bool IsEquipmentCatalogValid()
{
    const auto& catalog = GetEquipmentCatalog();
    if (catalog.empty() || catalog.size() > EquipmentCapacity) return false;
    std::set<EquipmentId> ids;
    std::set<std::string> actions;
    for (const auto* equipment : catalog)
    {
        if (!equipment || !equipment->GetId() || !ids.insert(equipment->GetId()).second ||
            !equipment->GetActionName() || !*equipment->GetActionName() ||
            !actions.insert(equipment->GetActionName()).second) return false;
        if (!equipment->GetName().english || !equipment->GetName().russian ||
            !equipment->GetHudName().english || !equipment->GetHudName().russian ||
            !equipment->GetUseLabel().english || !equipment->GetUseLabel().russian) return false;
        for (const auto* suffix : equipment->GetHudObjects())
            if (!suffix || !*suffix) return false;
        const auto& none = equipment->GetTier(WeaponTier::None);
        if (none.price || none.uses || none.cooldownMs) return false;
        for (unsigned i = 1; i <= 3; ++i)
            if (equipment->GetTier(static_cast<WeaponTier>(i)).price <
                equipment->GetTier(static_cast<WeaponTier>(i - 1)).price) return false;
    }
    return true;
}

const WeaponTierSpec& Equipment::GetTier(WeaponTier tier) const
{
    const auto index = static_cast<unsigned>(tier);
    return m_tiers[index < m_tiers.size() ? index : 0];
}

EquipmentText GetEquipmentTierName(WeaponTier tier)
{
    static constexpr EquipmentText names[] = {{"No equipment", L"Без оснащения"},
        {"Pro", L"Про"}, {"Super Pro", L"Супер Про"}, {"Ultimate", L"Ультимативный"}};
    const auto index = static_cast<unsigned>(tier);
    return names[index < 4 ? index : 0];
}

std::array<EquipmentDetail, 2> Equipment::GetDetails(WeaponTier previous, WeaponTier selected) const
{
    const auto& old = GetTier(previous);
    const auto& spec = GetTier(selected);
    std::array<EquipmentDetail, 2> result;
    char en[128]{}; wchar_t ru[128]{};
    std::snprintf(en, sizeof(en), "Uses: %u -> %u", old.uses, spec.uses);
    std::swprintf(ru, 128, L"Использования: %u → %u", old.uses, spec.uses);
    result[0] = {en, ru};
    std::snprintf(en, sizeof(en), "Cooldown: %u -> %u s", old.cooldownMs / 1000, spec.cooldownMs / 1000);
    std::swprintf(ru, 128, L"Перезарядка: %u → %u с", old.cooldownMs / 1000, spec.cooldownMs / 1000);
    result[1] = {en, ru};
    return result;
}
} // namespace cpa
