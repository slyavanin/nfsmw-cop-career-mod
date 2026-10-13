#include "weapon/equipment_profile.hpp"
#include "game/game.hpp"
#include "core/serializer.hpp"
#include "platform/save_game_file.hpp"
#include "platform/mw05/equipment.hpp"
#include "platform/mw05/native.hpp"
#include "ui/frontend/frontend_database.hpp"
#include <cstring>

namespace cpa
{
namespace
{
constexpr std::size_t LegacyFileSize = 4 + 4 + 8 + 200 * 15 + 4;
// Fixed capacity independent of catalog order/count. Unknown IDs are retained.
constexpr std::size_t FileSize = 4 + 4 + 8 + 200 * (14 + EquipmentCapacity * 5) + 4;
constexpr EquipmentId LegacySpikeStripId = 1;
constexpr std::uint32_t Magic = 0x51455043, Version = 2;
using Buffer = std::vector<std::uint8_t>;
std::uint32_t Checksum(const Buffer& bytes)
{
    std::uint32_t hash = 2166136261u;
    for (std::size_t i = 0; i < bytes.size() - 4; ++i) hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}
bool SameCar(const nfs::CarRecordSnapshot& a, const nfs::CarRecordSnapshot& b)
{
    return a.key == b.key && a.frontendKey == b.frontendKey && a.vehicleKey == b.vehicleKey &&
        a.customizationHandle == b.customizationHandle && a.careerHandle == b.careerHandle;
}
}

bool CEquipmentProfile::Fingerprint(const char* path, std::uint64_t& result)
{
    const auto file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    std::array<std::uint8_t, 4096> bytes{};
    std::uint64_t hash = 14695981039346656037ull, size = 0;
    DWORD read = 0;
    bool ok = true;
    for (;;)
    {
        if (!ReadFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr)) { ok = false; break; }
        if (!read) break;
        size += read;
        if (size > 4 * 1024 * 1024) { ok = false; break; }
        for (DWORD i = 0; i < read; ++i) hash = (hash ^ bytes[i]) * 1099511628211ull;
    }
    ok = CloseHandle(file) && ok && size != 0;
    if (ok) result = hash;
    return ok;
}

bool CEquipmentProfile::Refresh()
{
    char path[MAX_PATH]{};
    if (!g_pGame->pCareer->GetPoliceCareerProfile().ResolveActiveNativePath(path, sizeof(path))) return false;
    if (m_path.empty() || lstrcmpiA(m_path.c_str(), path))
    {
        m_path = path;
        m_entries = {};
        ++m_revision;
        m_ready = Load();
    }
    return m_ready;
}

bool CEquipmentProfile::Load()
{
    std::uint64_t nativeHash = 0;
    if (!Fingerprint(m_path.c_str(), nativeHash)) return false;
    const auto sidecar = m_path + ".CopPlayerAllyEquipment";
    if (GetFileAttributesA(sidecar.c_str()) == INVALID_FILE_ATTRIBUTES)
        return GetLastError() == ERROR_FILE_NOT_FOUND;
    Buffer bytes(FileSize);
    std::size_t size = 0;
    if (!SaveGameFile::Read(sidecar.c_str(), bytes.data(), bytes.size(), size) ||
        (size != LegacyFileSize && size != FileSize)) return false;
    bytes.resize(size);
    auto reader = Serializer::CreateReader(bytes.data(), bytes.size());
    std::uint32_t magic = 0, version = 0, checksum = 0;
    std::uint64_t savedHash = 0;
    reader.Value("magic", magic); reader.Value("version", version); reader.Value("nativeHash", savedHash);
    if (magic != Magic || (version != 1 && version != Version) ||
        size != (version == 1 ? LegacyFileSize : FileSize)) return false;
    std::array<Entry, 200> entries{};
    for (auto& entry : entries)
    {
        reader.Value("key", entry.key); reader.Value("frontend", entry.frontendKey);
        reader.Value("vehicle", entry.vehicleKey); reader.Value("customization", entry.customization);
        reader.Value("career", entry.career);
        const auto count = version == 1 ? 1u : EquipmentCapacity;
        for (std::size_t i = 0; i < count; ++i)
        {
            EquipmentId id = LegacySpikeStripId;
            std::uint8_t tier = 0;
            if (version != 1) reader.Value("equipment", id);
            reader.Value("tier", tier);
            if (tier > 3) return false;
            if (version == 1 && tier == 0) id = 0;
            if (!id) { if (tier) return false; continue; }
            if (!tier || !entry.tiers.emplace(id, static_cast<WeaponTier>(tier)).second) return false;
        }
        if (entry.tiers.size() > EquipmentSlotCount)
        {
            runtime::CPlatformSystem::LogMessage("Equipment save exceeds two slots per car; purchases disabled, sidecar preserved");
            return false;
        }
        if (entry.key == 0xFFFFFFFFu ? !entry.tiers.empty() :
            entry.tiers.empty() || entry.customization >= game::layout::FECustomizationRecordCount ||
            entry.career >= game::layout::FECareerRecordCount) return false;
    }
    for (std::size_t i = 0; i < entries.size(); ++i)
        if (entries[i].key != 0xFFFFFFFFu)
            for (std::size_t j = 0; j < i; ++j)
                if (entries[i].key == entries[j].key) return false;
    reader.Value("checksum", checksum);
    if (!reader.IsComplete() || magic != Magic || savedHash != nativeHash || checksum != Checksum(bytes))
    {
        runtime::CPlatformSystem::LogMessage("Equipment save does not match native profile; purchases disabled, sidecar preserved");
        return false;
    }
    m_entries = entries;
    return true;
}

bool CEquipmentProfile::Save(std::uint64_t fingerprint)
{
    Buffer bytes(FileSize);
    auto writer = Serializer::CreateWriter(bytes.data(), bytes.size());
    auto magic = Magic, version = Version;
    writer.Value("magic", magic); writer.Value("version", version); writer.Value("nativeHash", fingerprint);
    for (auto& entry : m_entries)
    {
        if (entry.tiers.size() > EquipmentSlotCount) return false;
        writer.Value("key", entry.key); writer.Value("frontend", entry.frontendKey);
        writer.Value("vehicle", entry.vehicleKey); writer.Value("customization", entry.customization);
        writer.Value("career", entry.career);
        auto it = entry.tiers.begin();
        for (std::size_t i = 0; i < EquipmentCapacity; ++i)
        {
            EquipmentId id = 0;
            std::uint8_t tier = 0;
            if (it != entry.tiers.end()) { id = it->first; tier = static_cast<std::uint8_t>(it->second); ++it; }
            writer.Value("equipment", id); writer.Value("tier", tier);
        }
    }
    auto checksum = Checksum(bytes);
    writer.Value("checksum", checksum);
    return writer.IsComplete() && SaveGameFile::Replace((m_path + ".CopPlayerAllyEquipment").c_str(), bytes.data(), bytes.size());
}

void CEquipmentProfile::OnNativeFileClosed(const char* path, bool written)
{
    const ScopedCriticalSection guard(m_lock);
    if (!written)
    {
        m_path = path;
        m_entries = {};
        ++m_revision;
        m_ready = Load();
        return;
    }
    if (m_path.empty() || lstrcmpiA(path, m_path.c_str())) return;
    if (!m_ready) return;
    std::uint64_t hash = 0;
    if (!Fingerprint(path, hash) || !Save(hash))
        runtime::CPlatformSystem::LogMessage("Equipment sidecar save failed after native save; in-memory upgrades retained for retry");
}

void CEquipmentProfile::OnNativeFileOpening(const char* path, bool written)
{
    if (!written) return;
    const ScopedCriticalSection guard(m_lock);
    // Capture the matching sidecar BEFORE CreateFile can truncate the old save,
    // even when Equipment has not been visited during this game session.
    if (m_path.empty() || lstrcmpiA(path, m_path.c_str()))
    {
        m_path = path;
        m_entries = {};
        ++m_revision;
        m_ready = Load();
        // A new native profile has no previous equipment to preserve.
        if (!m_ready && GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND)
            m_ready = true;
    }
}

bool CEquipmentProfile::Capture(std::uint32_t key, EquipmentCar& result)
{
    const ScopedCriticalSection guard(m_lock);
    if (!Refresh()) return false;
    const auto cars = nfs::FrontendDatabaseView::Get().GetUserProfile().GetCars();
    nfs::CarRecordSnapshot car{};
    if (!cars.ReadCar(key, car) || !nfs::CarRecordView(cars.FindCarRecordByKey(key)).IsCareerVehicle() ||
        car.customizationHandle >= game::layout::FECustomizationRecordCount ||
        car.careerHandle >= game::layout::FECareerRecordCount) return false;
    result = {m_revision, car};
    return true;
}

bool CEquipmentProfile::Matches(const EquipmentCar& context) const
{
    nfs::CarRecordSnapshot current{};
    const auto cars = nfs::FrontendDatabaseView::Get().GetUserProfile().GetCars();
    return m_ready && context.profileRevision == m_revision &&
        cars.ReadCar(context.car.key, current) && SameCar(current, context.car) &&
        nfs::CarRecordView(cars.FindCarRecordByKey(context.car.key)).IsCareerVehicle();
}

bool CEquipmentProfile::IsCurrent(const EquipmentCar& car)
{
    const ScopedCriticalSection guard(m_lock);
    return Refresh() && Matches(car);
}

CEquipmentProfile::Entry* CEquipmentProfile::Find(const nfs::CarRecordSnapshot& car)
{
    for (auto& entry : m_entries)
        if (entry.key == car.key && entry.frontendKey == car.frontendKey && entry.vehicleKey == car.vehicleKey &&
            entry.customization == car.customizationHandle && entry.career == car.careerHandle) return &entry;
    return nullptr;
}

WeaponTier CEquipmentProfile::GetTier(const EquipmentCar& car, EquipmentId id)
{
    const ScopedCriticalSection guard(m_lock);
    if (!Matches(car)) return WeaponTier::None;
    const auto* entry = Find(car.car);
    if (!entry) return WeaponTier::None;
    const auto tier = entry->tiers.find(id);
    return tier == entry->tiers.end() ? WeaponTier::None : tier->second;
}

bool CEquipmentProfile::ReadCash(std::uint32_t& cash) const
{
    auto* profile = nfs::FrontendDatabaseView::Get().GetUserProfile().GetNativeObject();
    if (!GameMemory::IsReadable(profile, game::mw05::equipment::ProfileCash + 4)) return false;
    cash = game::GetField<std::uint32_t>(profile, game::mw05::equipment::ProfileCash);
    return true;
}

EquipmentPurchase CEquipmentProfile::ApplyChanges(const EquipmentCar& car, const std::vector<EquipmentChange>& changes)
{
    const ScopedCriticalSection guard(m_lock);
    if (!Refresh() || !Matches(car) || !g_pGame->pCareer->HasActivePoliceCareer() ||
        !IsEquipmentCatalogValid() ||
        !GameMemory::MatchesCode(game::mw05::equipment::DebitCash, game::mw05::equipment::DebitSignature))
        return EquipmentPurchase::Unavailable;
    if (changes.empty()) return EquipmentPurchase::AlreadyOwned;
    const auto* installed = Find(car.car);
    auto tiers = installed ? installed->tiers : std::map<EquipmentId, WeaponTier>{};
    std::map<EquipmentId, bool> seen;
    std::uint64_t price = 0;
    for (const auto& change : changes)
    {
        const auto* equipment = FindEquipment(change.id);
        if (!equipment || !equipment->IsAvailable() || !seen.emplace(change.id, true).second ||
            change.tier > WeaponTier::Ultimate) return EquipmentPurchase::Unavailable;
        const auto old = tiers.find(change.id);
        const auto previous = old == tiers.end() ? WeaponTier::None : old->second;
        if (previous != change.previous || (change.tier != WeaponTier::None && change.tier < previous))
            return EquipmentPurchase::Unavailable;
        if (change.tier == WeaponTier::None) tiers.erase(change.id);
        else
        {
            price += equipment->GetTier(change.tier).price - equipment->GetTier(previous).price;
            tiers[change.id] = change.tier;
        }
    }
    // Validate the final loadout so removal and replacement can share one checkout.
    if (tiers.size() > EquipmentSlotCount) return EquipmentPurchase::EquipmentLimit;
    std::uint32_t cash = 0;
    if (!ReadCash(cash)) return EquipmentPurchase::Unavailable;
    if (price > cash) return EquipmentPurchase::InsufficientCash;
    // All allocations and validations precede the irreversible native debit.
    auto entries = m_entries;
    Entry* target = nullptr;
    for (auto& entry : entries) if (entry.key == car.car.key) { target = &entry; break; }
    if (!target) for (auto& entry : entries) if (entry.key == 0xFFFFFFFFu) { target = &entry; break; }
    if (!target) return EquipmentPurchase::Unavailable;
    *target = {car.car.key, car.car.frontendKey, car.car.vehicleKey,
        car.car.customizationHandle, car.car.careerHandle, std::move(tiers)};
    if (target->tiers.empty()) *target = {};
    auto* profile = nfs::FrontendDatabaseView::Get().GetUserProfile().GetNativeObject();
    using Debit = void(CPA_THISCALL*)(void*, std::uint32_t);
    if (price) GameMemory::GetRebasedFunction<Debit>(game::mw05::equipment::DebitCash)(
        reinterpret_cast<std::uint8_t*>(profile) + game::mw05::equipment::ProfileMoney, static_cast<std::uint32_t>(price));
    m_entries.swap(entries);
    // Publish version 2 only together with the next successful native save.
    return EquipmentPurchase::Purchased;
}

void CEquipmentProfile::OnCarRemoved(native::PlayerCarDatabase* database, std::uint32_t key)
{
    const ScopedCriticalSection guard(m_lock);
    if (database != nfs::FrontendDatabaseView::Get().GetUserProfile().GetCars().GetNativeObject()) return;
    for (auto& entry : m_entries) if (entry.key == key) entry = {};
    ++m_revision; // A reused slot must not satisfy an old purchase confirmation.
}
} // namespace cpa
