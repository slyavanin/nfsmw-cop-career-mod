#pragma once
#include "career/player_car_database.hpp"
#include "platform/critical_section.hpp"
#include "weapon/weapon_catalog.hpp"
#include <array>
#include <string>

namespace cpa
{
struct EquipmentCar
{
    std::uint64_t profileRevision = 0;
    nfs::CarRecordSnapshot car{};
};

enum class EquipmentPurchase { Purchased, AlreadyOwned, InsufficientCash, Unavailable };

// Common to racer/police profiles. Native file hooks publish this sidecar only
// after a native save, so merely visiting a menu never persists unpaid upgrades.
class CEquipmentProfile final
{
public:
    bool Capture(std::uint32_t key, EquipmentCar& result);
    bool IsCurrent(const EquipmentCar& car);
    WeaponTier GetTier(const EquipmentCar& car);
    EquipmentPurchase Purchase(const EquipmentCar& car, WeaponTier tier);
    bool Remove(const EquipmentCar& car);
    void OnNativeFileOpening(const char* path, bool written);
    void OnNativeFileClosed(const char* path, bool written);
    void OnCarRemoved(native::PlayerCarDatabase* database, std::uint32_t key);
    bool ReadCash(std::uint32_t& cash) const;

private:
    struct Entry
    {
        std::uint32_t key = 0xFFFFFFFFu, frontendKey = 0, vehicleKey = 0;
        std::uint8_t customization = 0xFF, career = 0xFF;
        WeaponTier tier = WeaponTier::None;
    };
    bool Refresh();
    bool Matches(const EquipmentCar& car) const;
    Entry* Find(const nfs::CarRecordSnapshot& car);
    bool Load();
    bool Save(std::uint64_t fingerprint);
    static bool Fingerprint(const char* path, std::uint64_t& result);
    mutable CriticalSection m_lock;
    std::array<Entry, 200> m_entries{};
    std::string m_path;
    std::uint64_t m_revision = 0;
    bool m_ready = false;
};
} // namespace cpa
