#pragma once
#include "input/input_listener.hpp"
#include "world/world_vehicle_ref.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <utility>

namespace cpa
{
using EquipmentId = std::uint32_t; // Persistent nonzero ID; never use catalog indices in saves.
enum class WeaponTier : std::uint8_t { None, Pro, SuperPro, Ultimate };
enum class WeaponUseResult { Deployed, Unavailable, InvalidSource, NotEquipped, OutOfUses, Cooldown, DeploymentLimit, PlacementFailed };
struct WeaponTierSpec
{
    std::uint32_t price; // Total investment; upgrading pays the difference.
    std::uint32_t uses;
    std::uint32_t cooldownMs;
};
struct EquipmentText
{
    const char* english;
    const wchar_t* russian;
};
struct EquipmentDetail
{
    std::string english;
    std::wstring russian;
};

// One instance owns a type's description and world effects. Per-car ownership,
// ammo and cooldown are managed by the profile and weapon system respectively.
class Equipment
{
public:
    Equipment(EquipmentId id, EquipmentText name, EquipmentText hudName, EquipmentText useLabel,
              const char* actionName, EInputKey key, std::array<WeaponTierSpec, 4> tiers,
              std::uint32_t icon, std::vector<const char*> hudObjects = {})
        : m_id(id), m_name(name), m_hudName(hudName), m_useLabel(useLabel), m_actionName(actionName),
          m_key(key), m_tiers(tiers), m_icon(icon), m_hudObjects(std::move(hudObjects)) {}
    virtual ~Equipment() = default;
    Equipment(const Equipment&) = delete;
    Equipment& operator=(const Equipment&) = delete;
    EquipmentId GetId() const { return m_id; }
    EquipmentText GetName() const { return m_name; }
    EquipmentText GetHudName() const { return m_hudName; }
    EquipmentText GetUseLabel() const { return m_useLabel; }
    const char* GetActionName() const { return m_actionName; }
    EInputKey GetKey() const { return m_key; }
    std::uint32_t GetIcon() const { return m_icon; }
    // Decoration suffixes relative to each HUD card, e.g. "BELT".
    const std::vector<const char*>& GetHudObjects() const { return m_hudObjects; }
    const WeaponTierSpec& GetTier(WeaponTier tier) const;
    virtual bool IsAvailable() const = 0;
    virtual WeaponUseResult Deploy(WorldVehicleRef source, WeaponTier tier) = 0;
    virtual void Update(std::uint32_t) {}
    // Called after the old native world may already have been destroyed.
    virtual void ResetWorld() {}
    virtual std::array<EquipmentDetail, 2> GetDetails(WeaponTier previous, WeaponTier selected) const;
private:
    EquipmentId m_id;
    EquipmentText m_name, m_hudName, m_useLabel;
    const char* m_actionName;
    EInputKey m_key;
    std::array<WeaponTierSpec, 4> m_tiers;
    std::uint32_t m_icon;
    std::vector<const char*> m_hudObjects;
};

inline constexpr std::size_t EquipmentSlotCount = 2;

// Capacity matches the customization carousel; IDs, not order, are persistent.
inline constexpr std::size_t EquipmentCapacity = 32;
const std::vector<Equipment*>& GetEquipmentCatalog();
Equipment* FindEquipment(EquipmentId id);
bool IsEquipmentCatalogValid();
EquipmentText GetEquipmentTierName(WeaponTier tier);
} // namespace cpa
