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
constexpr std::size_t FileSize = 4 + 4 + 8 + 200 * 15 + 4;
constexpr std::uint32_t Magic = 0x51455043, Version = 1;
using Buffer = std::array<std::uint8_t, FileSize>;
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
    Buffer bytes{};
    std::size_t size = 0;
    if (!SaveGameFile::Read(sidecar.c_str(), bytes.data(), bytes.size(), size) || size != bytes.size()) return false;
    auto reader = Serializer::CreateReader(bytes.data(), bytes.size());
    std::uint32_t magic = 0, version = 0, checksum = 0;
    std::uint64_t savedHash = 0;
    reader.Value("magic", magic); reader.Value("version", version); reader.Value("nativeHash", savedHash);
    auto entries = m_entries;
    for (auto& entry : entries)
    {
        std::uint8_t tier = 0;
        reader.Value("key", entry.key); reader.Value("frontend", entry.frontendKey);
        reader.Value("vehicle", entry.vehicleKey); reader.Value("customization", entry.customization);
        reader.Value("career", entry.career); reader.Value("tier", tier);
        if (tier > 3 || (entry.key == 0xFFFFFFFFu ? tier != 0 :
            tier == 0 || entry.customization >= game::layout::FECustomizationRecordCount ||
            entry.career >= game::layout::FECareerRecordCount)) return false;
        entry.tier = static_cast<WeaponTier>(tier);
    }
    for (std::size_t i = 0; i < entries.size(); ++i)
        if (entries[i].key != 0xFFFFFFFFu)
            for (std::size_t j = 0; j < i; ++j)
                if (entries[i].key == entries[j].key) return false;
    reader.Value("checksum", checksum);
    if (!reader.IsComplete() || magic != Magic || version != Version || savedHash != nativeHash || checksum != Checksum(bytes))
    {
        runtime::CPlatformSystem::LogMessage("Equipment save does not match native profile; purchases disabled, sidecar preserved");
        return false;
    }
    m_entries = entries;
    return true;
}

bool CEquipmentProfile::Save(std::uint64_t fingerprint)
{
    Buffer bytes{};
    auto writer = Serializer::CreateWriter(bytes.data(), bytes.size());
    auto magic = Magic, version = Version;
    writer.Value("magic", magic); writer.Value("version", version); writer.Value("nativeHash", fingerprint);
    for (auto& entry : m_entries)
    {
        auto tier = static_cast<std::uint8_t>(entry.tier);
        writer.Value("key", entry.key); writer.Value("frontend", entry.frontendKey);
        writer.Value("vehicle", entry.vehicleKey); writer.Value("customization", entry.customization);
        writer.Value("career", entry.career); writer.Value("tier", tier);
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

WeaponTier CEquipmentProfile::GetTier(const EquipmentCar& car)
{
    const ScopedCriticalSection guard(m_lock);
    if (!Matches(car)) return WeaponTier::None;
    const auto* entry = Find(car.car);
    return entry ? entry->tier : WeaponTier::None;
}

bool CEquipmentProfile::ReadCash(std::uint32_t& cash) const
{
    auto* profile = nfs::FrontendDatabaseView::Get().GetUserProfile().GetNativeObject();
    if (!GameMemory::IsReadable(profile, game::mw05::equipment::ProfileCash + 4)) return false;
    cash = game::GetField<std::uint32_t>(profile, game::mw05::equipment::ProfileCash);
    return true;
}

EquipmentPurchase CEquipmentProfile::Purchase(const EquipmentCar& car, WeaponTier tier)
{
    const ScopedCriticalSection guard(m_lock);
    if (!Refresh() || !Matches(car) || !g_pGame->pCareer->HasActivePoliceCareer() ||
        tier < WeaponTier::Pro || tier > WeaponTier::Ultimate ||
        !GameMemory::MatchesCode(game::mw05::equipment::DebitCash, game::mw05::equipment::DebitSignature))
        return EquipmentPurchase::Unavailable;
    auto* entry = Find(car.car);
    const auto previous = entry ? entry->tier : WeaponTier::None;
    if (tier <= previous) return EquipmentPurchase::AlreadyOwned;
    const auto price = GetSpikeStripTier(tier).price - GetSpikeStripTier(previous).price;
    std::uint32_t cash = 0;
    if (!ReadCash(cash)) return EquipmentPurchase::Unavailable;
    if (cash < price) return EquipmentPurchase::InsufficientCash;
    if (!entry)
    {
        // A native slot can be recycled outside the ordinary sale path.
        // Replace its stale identity instead of serializing duplicate keys.
        for (auto& candidate : m_entries)
            if (candidate.key == car.car.key) { entry = &candidate; break; }
    }
    if (!entry)
    {
        for (auto& candidate : m_entries)
            if (candidate.key == 0xFFFFFFFFu) { entry = &candidate; break; }
    }
    if (!entry) return EquipmentPurchase::Unavailable;
    auto* profile = nfs::FrontendDatabaseView::Get().GetUserProfile().GetNativeObject();
    using Debit = void(CPA_THISCALL*)(void*, std::uint32_t);
    GameMemory::GetRebasedFunction<Debit>(game::mw05::equipment::DebitCash)(
        reinterpret_cast<std::uint8_t*>(profile) + game::mw05::equipment::ProfileMoney, price);
    *entry = {car.car.key, car.car.frontendKey, car.car.vehicleKey, car.car.customizationHandle, car.car.careerHandle, tier};
    // Persist together with the next native save, not against the old cash on disk.
    return EquipmentPurchase::Purchased;
}

bool CEquipmentProfile::Remove(const EquipmentCar& car)
{
    const ScopedCriticalSection guard(m_lock);
    if (!Refresh() || !Matches(car) || !g_pGame->pCareer->HasActivePoliceCareer()) return false;
    auto* entry = Find(car.car);
    if (!entry) return true;
    // Like stock performance replacement (0x7A4C93), retain only the selected
    // level. Performance parts have no trade-in entry (0x7B58D5).
    // Persist the empty slot together with the next native save.
    *entry = {};
    return true;
}

void CEquipmentProfile::OnCarRemoved(native::PlayerCarDatabase* database, std::uint32_t key)
{
    const ScopedCriticalSection guard(m_lock);
    if (database != nfs::FrontendDatabaseView::Get().GetUserProfile().GetCars().GetNativeObject()) return;
    for (auto& entry : m_entries) if (entry.key == key) entry = {};
    ++m_revision; // A reused slot must not satisfy an old purchase confirmation.
}
} // namespace cpa
