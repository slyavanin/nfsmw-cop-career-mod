#pragma once
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Career/PlayerCarDatabase.h>
#include "platform/critical_section.hpp"
#include "weapon/weapon_catalog.hpp"
#include <array>
#include <string>
#include <map>
#include <vector>

namespace cpa
{
struct EquipmentCar
{
    std::uint64_t profileRevision = 0;
    nfs::CarRecordSnapshot car{};
};

enum class EquipmentPurchase { Purchased, AlreadyOwned, InsufficientCash, EquipmentLimit, Unavailable };

struct EquipmentChange
{
    EquipmentId id;
    WeaponTier previous;
    WeaponTier tier;
};

// Common to racer/police profiles. Native file hooks publish this sidecar only
// after a native save, so merely visiting a menu never persists unpaid upgrades.
class CEquipmentProfile final
{
public:
    bool Capture(std::uint32_t key, EquipmentCar& result);
    bool IsCurrent(const EquipmentCar& car);
    WeaponTier GetTier(const EquipmentCar& car, EquipmentId id);
    // Validate every position before one debit and one in-memory commit.
    EquipmentPurchase ApplyChanges(const EquipmentCar& car, const std::vector<EquipmentChange>& changes);
    void OnNativeFileOpening(const char* path, bool written);
    void OnNativeFileClosed(const char* path, bool written);
    void OnCarRemoved(native::PlayerCarDatabase* database, std::uint32_t key);
    bool ReadCash(std::uint32_t& cash) const;

private:
    struct Entry
    {
        std::uint32_t key = 0xFFFFFFFFu, frontendKey = 0, vehicleKey = 0;
        std::uint8_t customization = 0xFF, career = 0xFF;
        std::map<EquipmentId, WeaponTier> tiers;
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
