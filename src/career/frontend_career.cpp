#include "career/frontend_career.hpp"
#include "game/game.hpp"
#include "nfs/mw05/constants.hpp"

#include <array>
#include <cstring>
#include <cstdio>
#include <cctype>

#include "campaign/police_fleet.hpp"
#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::career
{
namespace
{
constexpr char kCareerGaragePackage[] = "GarageMain.fng";
constexpr char kCareerCarSelectPackage[] = "Car_Select.fng";
constexpr std::uint32_t kUnusedCarRecord = game::car_record::InvalidKey;
static_assert(game::layout::FECarRecordIdentityA == 4 && game::layout::FECarRecordIdentityB == 8);
constexpr std::uint32_t kRecordCategoryMask = 0x000F0000u;
constexpr std::uint32_t kCareerRecordBit = 0x00000002u;
constexpr std::uint32_t kRecordSubtypeMask = 0x0000FFFFu;

// Borrowed only for the current frontend operation. Neither pointer survives
// profile changes; resolving the car database always validates the same extent.
struct CareerCarContext
{
    std::uint8_t* frontendDatabase = nullptr;
    std::uint8_t* userProfile = nullptr;
};

CareerCarContext ResolveCareerCarContext()
{
    auto** slot = reinterpret_cast<std::uint8_t**>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::global::FrontendDatabase
    ));
    if (!g_pGame->pPlatform->pMemory->IsReadable(slot) || !g_pGame->pPlatform->pMemory->IsReadable(
            *slot,
            game::layout::FrontendDatabaseMinimumReadableSize
        ))
    {
        return {};
    }
    auto* profile = game::Field<std::uint8_t*>(*slot, game::layout::FrontendDatabaseUserProfile);
    if (!g_pGame->pPlatform->pMemory->IsReadable(
        profile,
        game::layout::UserProfilePlayerCarDatabase + game::layout::FEPlayerCarDatabaseSize
    ))
    {
        return {};
    }
    return {*slot, profile};
}

bool SelectCurrentCar(std::uint8_t* frontendDatabase, std::uint8_t* userProfile, std::uint32_t carKey)
{
    if (carKey == kUnusedCarRecord || !g_pGame->pPlatform->pMemory->IsReadable(
            frontendDatabase,
            game::layout::FrontendDatabaseMinimumReadableSize
        ) || !g_pGame->pPlatform->pMemory->IsReadable(
            userProfile,
            game::layout::UserProfileCurrentCar + sizeof(std::uint32_t)
        ))
    {
        return false;
    }

    const std::uint32_t activePlayer = game::Field<const std::uint32_t>(
        frontendDatabase,
        game::layout::FrontendDatabaseActivePlayer
    );
    if (activePlayer >= game::layout::FrontendDatabasePlayerCount)
    {
        return false;
    }
    const std::size_t activeCarOffset = game::layout::FrontendDatabasePlayerState + activePlayer *
                                        game::layout::FrontendDatabasePlayerStateStride +
                                        game::layout::FrontendDatabasePlayerStateCurrentCar;
    if (!g_pGame->pPlatform->pMemory->IsReadable(frontendDatabase, activeCarOffset + sizeof(std::uint32_t)))
    {
        return false;
    }

    // Match the two writes made by the stock selector at speed.exe 0x57F620
    // and 0x57F632. The second location is the source used by frontend car
    // construction while no career race context is active.
    game::Field<std::uint32_t>(userProfile, game::layout::UserProfileCurrentCar) = carKey;
    game::Field<std::uint32_t>(frontendDatabase, activeCarOffset) = carKey;
    return true;
}

constexpr std::uint32_t VehicleBit(std::size_t index)
{
    return 1u << index;
}

struct FleetCandidate final
{
    std::size_t fleetIndex = 0;
    std::uint32_t sourceKey = 0;
    std::uint32_t identityA = 0;
    std::uint32_t identityB = 0;
    bool hasSourceRecord = false;
};

struct PlayerCarDatabaseView final
{
    explicit PlayerCarDatabaseView(std::uint8_t* database) :
        database(database)
    {
    }

    std::uint8_t* CarRecord(std::size_t index) const
    {
        return database + game::layout::FEPlayerCarRecordOffset + index * game::layout::FEPlayerCarRecordStride;
    }

    bool IsCarRecordUsed(std::size_t index) const
    {
        return game::Field<const std::uint32_t>(CarRecord(index), game::layout::FECarRecordKey) != kUnusedCarRecord;
    }

    bool IsCareerVehicleRecord(const std::uint8_t* record) const
    {
        if (!g_pGame->pPlatform->pMemory->IsReadable(
            record,
            game::layout::FECarRecordFilterBits + sizeof(std::uint32_t)
        ))
        {
            return false;
        }
        const std::uint32_t filter = game::Field<const std::uint32_t>(record, game::layout::FECarRecordFilterBits);
        const std::uint32_t subtype = filter & kRecordSubtypeMask;
        return (filter & kRecordCategoryMask) != 0 && (subtype == kCareerRecordBit || subtype == 0u);
    }

    bool IsCareerVehicleVisible(const std::uint8_t* record) const
    {
        return IsCareerVehicleRecord(record) && (game::Field<const std::uint32_t>(
                                                     record,
                                                     game::layout::FECarRecordFilterBits
                                                 ) & kCareerRecordBit) != 0;
    }

    std::uint8_t* FindCarRecordByKey(std::uint32_t key) const
    {
        if (key == kUnusedCarRecord)
        {
            return nullptr;
        }
        for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
        {
            auto* record = CarRecord(index);
            if (IsCarRecordUsed(index) && game::Field<const std::uint32_t>(record, game::layout::FECarRecordKey) == key)
            {
                return record;
            }
        }
        return nullptr;
    }

    bool HasSource(std::uint32_t sourceKey) const
    {
        for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
        {
            if (IsCarRecordUsed(index) && game::Field<const std::uint32_t>(
                    CarRecord(index),
                    game::layout::FECarRecordKey
                ) == sourceKey)
            {
                return true;
            }
        }
        return false;
    }

    std::uint8_t* FindCareerVehicle(std::uint32_t identityA, std::uint32_t identityB, std::uint32_t sourceKey) const
    {
        for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
        {
            auto* record = CarRecord(index);
            if (!IsCarRecordUsed(index))
            {
                continue;
            }
            if (game::Field<const std::uint32_t>(record, game::layout::FECarRecordIdentityA) != identityA || game::Field
                <const std::uint32_t>(record, game::layout::FECarRecordIdentityB) != identityB || game::Field<const
                    std::uint32_t>(record, game::layout::FECarRecordKey) == sourceKey)
            {
                continue;
            }
            const std::uint32_t filter = game::Field<const std::uint32_t>(record, game::layout::FECarRecordFilterBits);
            const std::uint32_t subtype = filter & kRecordSubtypeMask;
            if ((filter & kRecordCategoryMask) != 0 && (subtype == kCareerRecordBit || subtype == 0u))
            {
                return record;
            }
        }
        return nullptr;
    }

    void SetCareerVehicleVisible(std::uint8_t* record, bool visible) const
    {
        if (!record)
        {
            return;
        }
        auto& filter = game::Field<std::uint32_t>(record, game::layout::FECarRecordFilterBits);
        if (visible)
        {
            filter |= kCareerRecordBit;
        }
        else
        {
            filter &= ~kCareerRecordBit;
        }
    }

    std::uint32_t FirstVisibleCareerVehicleKey(
        const std::array<std::uint8_t*, kPoliceFleetVehicleCount>& excluded
    ) const
    {
        for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
        {
            const auto* record = CarRecord(index);
            if (!IsCarRecordUsed(index))
            {
                continue;
            }
            bool isExcluded = false;
            for (const auto* excludedRecord : excluded)
            {
                if (record == excludedRecord)
                {
                    isExcluded = true;
                    break;
                }
            }
            if (!isExcluded && IsCareerVehicleVisible(record))
            {
                return game::Field<const std::uint32_t>(record, game::layout::FECarRecordKey);
            }
        }
        return kUnusedCarRecord;
    }

    std::size_t FreeCarRecordCount() const
    {
        std::size_t count = 0;
        for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
        {
            if (!IsCarRecordUsed(index))
            {
                ++count;
            }
        }
        return count;
    }

    std::size_t FreeCustomizationRecordCount() const
    {
        std::size_t count = 0;
        for (std::size_t index = 0; index < game::layout::FECustomizationRecordCount; ++index)
        {
            const std::size_t offset = game::layout::FECustomizationRecordOffset + index *
                                       game::layout::FECustomizationRecordStride +
                                       game::layout::FECustomizationRecordAllocation;
            if (game::Field<const std::uint8_t>(database, offset) == game::car_record::InvalidIndex)
            {
                ++count;
            }
        }
        return count;
    }

    std::size_t FreeCareerRecordCount() const
    {
        std::size_t count = 0;
        for (std::size_t index = 0; index < game::layout::FECareerRecordCount; ++index)
        {
            const std::size_t offset = game::layout::FECareerRecordOffset + index * game::layout::FECareerRecordStride;
            if (game::Field<const std::uint8_t>(database, offset) == game::car_record::InvalidIndex)
            {
                ++count;
            }
        }
        return count;
    }

    std::uint8_t* database = nullptr;
};

struct FleetModelIdentity
{
    std::uint32_t identityA = 0; // ecar collection
    std::uint32_t identityB = 0; // pvehicle collection
    std::uint32_t sourceKey = kUnusedCarRecord;
};

template <std::size_t N>
bool ModelSignature(std::uintptr_t address, const std::uint8_t (&expected)[N])
{
    const auto* code = reinterpret_cast<const void*>(g_pGame->pPlatform->pMemory->Rebase(address));
    return g_pGame->pPlatform->pMemory->IsExecutableAddress(code) && g_pGame->pPlatform->pMemory->IsReadable(code, N) &&
           !std::memcmp(code, expected, N);
}

bool ModelApiAvailable()
{
    static constexpr std::uint8_t hash[] = {0x8B, 0x44, 0x24, 0x04, 0x85, 0xC0};
    static constexpr std::uint8_t find[] = {0xA1, 0xBC, 0xDC, 0x90, 0x00, 0x56};
    static constexpr std::uint8_t construct[] = {0x6A, 0xFF, 0x68, 0x98, 0xCD, 0x86, 0x00};
    static constexpr std::uint8_t get[] = {0x8B, 0x49, 0x04, 0x85, 0xC9, 0x74, 0x05};
    static constexpr std::uint8_t destroy[] = {0x8B, 0x41, 0x04, 0x85, 0xC0, 0x74, 0x2A};
    static constexpr std::uint8_t initialize[] = {0x64, 0xA1, 0, 0, 0, 0, 0x6A, 0xFF, 0x68, 0x68, 0x20, 0x87, 0};
    // Verify once for this loaded executable; none of these entrypoints is patched by this mod.
    static const bool available = ModelSignature(game::address::function::BuildStringHash, hash) &&
                                  ModelSignature(game::address::function::AttribFindCollection, find) && ModelSignature(
                                      game::address::function::ConstructPVehicleAttributes,
                                      construct
                                  ) && ModelSignature(game::address::function::AttributeGet, get) && ModelSignature(
                                      game::address::function::DestroyAttributeInstance,
                                      destroy
                                  ) && ModelSignature(game::address::function::InitializeFECarRecord, initialize);
    return available;
}

bool ResolveFleetModel(const char* model, FleetModelIdentity& result)
{
    if (!ModelApiAvailable())
    {
        return false;
    }
    struct CacheEntry
    {
        const char* name = nullptr;
        FleetModelIdentity identity{};
    };
    static std::array<CacheEntry, kPoliceFleetVehicleCount> cache{};
    for (const auto& entry : cache)
    {
        if (entry.name == model && model)
        {
            result = entry.identity;
            return true;
        }
    }

    using Hash = std::uint32_t(CPA_CDECL*)(const char*);
    using Find = void*(CPA_CDECL*)(std::uint32_t, std::uint32_t);
    using Construct = void(CPA_THISCALL*)(void*, std::uint32_t, void*, unsigned);
    using Get = const std::uint32_t*(CPA_THISCALL*)(void*, std::uint32_t, unsigned);
    using Destroy = void(CPA_THISCALL*)(void*);
    const auto hash = reinterpret_cast<Hash>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::BuildStringHash
    ));
    const auto find = reinterpret_cast<Find>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::AttribFindCollection
    ));
    const auto construct = reinterpret_cast<Construct>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::ConstructPVehicleAttributes
    ));
    const auto get = reinterpret_cast<Get>(g_pGame->pPlatform->pMemory->Rebase(game::address::function::AttributeGet));
    const auto destroy = reinterpret_cast<Destroy>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::DestroyAttributeInstance
    ));
    if (!g_pGame->pPlatform->pMemory->IsExecutableAddress(reinterpret_cast<void*>(hash)) || !g_pGame->pPlatform->pMemory
        ->IsExecutableAddress(reinterpret_cast<void*>(find)) || !g_pGame->pPlatform->pMemory->
                                                                          IsExecutableAddress(
                                                                              reinterpret_cast<void*>(construct)
                                                                          ) || !g_pGame->pPlatform->pMemory->
        IsExecutableAddress(reinterpret_cast<void*>(get)) || !g_pGame->pPlatform->pMemory->IsExecutableAddress(
            reinterpret_cast<void*>(destroy)
        ))
    {
        return false;
    }
    char lower[64]{};
    if (!model || std::strlen(model) >= sizeof(lower))
    {
        return false;
    }
    for (std::size_t i = 0; model[i]; ++i)
    {
        lower[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(model[i])));
    }
    result.identityB = hash(lower);
    constexpr std::uint32_t pvehicleClass = 0x4A97EC8Fu;
    if (!find(pvehicleClass, result.identityB))
    {
        return false;
    }
    // Same pvehicle -> ecar RefSpec lookup as FEPlayerCarDB's stock catalog.
    // Attrib::Instance is 0x14 bytes, owns references, and must be destroyed.
    alignas(4) std::array<std::uint8_t, 0x14> instance{};
    construct(instance.data(), result.identityB, nullptr, 0);
    bool valid = false;
    if (game::Field<void*>(instance.data(), 4))
    {
        const auto* reference = get(instance.data(), 0x85885722u, 0);
        if (g_pGame->pPlatform->pMemory->IsReadable(reference, 12) && reference[0] && reference[1] && find(
                reference[0],
                reference[1]
            ))
        {
            result.identityA = reference[1];
            valid = true;
        }
    }
    destroy(instance.data());
    char sourceName[80]{};
    std::snprintf(sourceName, sizeof(sourceName), "cpa_model_%s", lower);
    result.sourceKey = hash(sourceName);
    if (!valid || (result.sourceKey == kUnusedCarRecord || result.sourceKey < game::layout::FEPlayerCarRecordCount))
    {
        return false;
    }
    for (auto& entry : cache)
    {
        if (!entry.name)
        {
            entry = {model, result};
            break;
        }
    }
    return true;
}

bool EnsureModelSource(const PlayerCarDatabaseView& records, const FleetModelIdentity& model)
{
    if (!ModelApiAvailable())
    {
        return false;
    }
    if (auto* existing = records.FindCarRecordByKey(model.sourceKey))
    {
        return game::Field<std::uint32_t>(existing, game::layout::FECarRecordIdentityA) == model.identityA &&
               game::Field<std::uint32_t>(existing, game::layout::FECarRecordIdentityB) == model.identityB;
    }
    using Initialize = void(CPA_THISCALL*)(void*);
    const auto initialize = reinterpret_cast<Initialize>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::InitializeFECarRecord
    ));
    if (!g_pGame->pPlatform->pMemory->IsExecutableAddress(reinterpret_cast<void*>(initialize)))
    {
        return false;
    }
    for (std::size_t i = 0; i < game::layout::FEPlayerCarRecordCount; ++i)
    {
        if (records.IsCarRecordUsed(i))
        {
            continue;
        }
        // Native stock initialization has no customization or career ownership.
        // Publish only after initializing a complete record on the stack.
        alignas(4) std::array<std::uint8_t, 0x14> source{};
        game::Field<std::uint32_t>(source.data(), game::layout::FECarRecordKey) = model.sourceKey;
        game::Field<std::uint32_t>(source.data(), game::layout::FECarRecordIdentityA) = model.identityA;
        game::Field<std::uint32_t>(source.data(), game::layout::FECarRecordIdentityB) = model.identityB;
        initialize(source.data());
        std::memcpy(records.CarRecord(i), source.data(), source.size());
        return true;
    }
    return false;
}

bool ContainsRecord(const std::array<std::uint8_t*, kPoliceFleetVehicleCount>& records, const std::uint8_t* record)
{
    if (!record)
    {
        return false;
    }
    for (const auto* candidate : records)
    {
        if (candidate == record)
        {
            return true;
        }
    }
    return false;
}
} // namespace

bool CFrontendCareer::IsCareerCarListPackage(const void* package)
{
    if (!g_pGame->pPlatform->pMemory->IsReadable(package, game::layout::FEPackageName + sizeof(void*)))
    {
        return false;
    }
    const auto* packageName = game::Field<const char* const>(package, game::layout::FEPackageName);
    if (!g_pGame->pPlatform->pMemory->IsReadable(packageName, 1u))
    {
        return false;
    }
    return (g_pGame->pPlatform->pMemory->IsReadable(packageName, sizeof(kCareerGaragePackage)) &&
            lstrcmpiA(packageName, kCareerGaragePackage) == 0) || (g_pGame->pPlatform->pMemory->IsReadable(
                                                                       packageName,
                                                                       sizeof(kCareerCarSelectPackage)
                                                                   ) && lstrcmpiA(
                                                                       packageName,
                                                                       kCareerCarSelectPackage
                                                                   ) == 0);
}

PoliceFleetIssueResult CFrontendCareer::IssueUnlockedPoliceFleet(
    std::uint8_t nPoliceCareerBin,
    std::uint32_t nPreferredServiceCar,
    std::uint32_t nPreferredRacerCar,
    std::size_t purchaseIndex
)
{
    PoliceFleetIssueResult result{};

    const auto context = ResolveCareerCarContext();
    if (!context.userProfile)
    {
        result.profileUnavailable = true;
        return result;
    }
    auto* frontendDatabase = context.frontendDatabase;
    auto* userProfile = context.userProfile;

    // Police progression belongs to the sidecar branch. Reading the native
    // CurrentBin here would silently mirror (and later overwrite) the racer's
    // Blacklist progress when both branches share one loaded player profile.
    result.currentBin = nPoliceCareerBin;
    if (!g_pGame->pCareer->pFleet->IsValidCareerBin(result.currentBin))
    {
        result.profileUnavailable = true;
        return result;
    }

    auto* playerCarDatabase = userProfile + game::layout::UserProfilePlayerCarDatabase;
    const PlayerCarDatabaseView records(playerCarDatabase);
    const std::uint32_t currentCar = game::Field<const std::uint32_t>(userProfile, game::layout::UserProfileCurrentCar);
    result.previousCar = currentCar;
    result.selectedCar = currentCar;
    if (m_pScopedUserProfile != userProfile)
    {
        m_pScopedUserProfile = userProfile;
        m_lastCivilianCar = nPreferredRacerCar;
        m_lastPoliceCar = nPreferredServiceCar;
    }

    using CreateCareerFn = void*(CPA_THISCALL*)(void*, std::uint32_t);
    using CaptureCarStableFn = void(CPA_THISCALL*)(void*);

    const auto createCareer = reinterpret_cast<CreateCareerFn>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::CreateNewCareerCar
    ));
    const auto captureCarStable = reinterpret_cast<CaptureCarStableFn>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::CaptureCarStable
    ));
    if (!g_pGame->pPlatform->pMemory->IsExecutableAddress(reinterpret_cast<const void*>(createCareer)) || !g_pGame->
        pPlatform->pMemory->IsExecutableAddress(reinterpret_cast<const void*>(captureCarStable)))
    {
        result.profileUnavailable = true;
        return result;
    }

    std::array<FleetCandidate, kPoliceFleetVehicleCount> candidates{};
    std::array<std::uint8_t*, kPoliceFleetVehicleCount> existingCareerRecords{};
    std::array<std::uint8_t*, kPoliceFleetVehicleCount> allPoliceRecords{};
    std::size_t candidateCount = 0;
    std::size_t requiredCarRecords = 0;
    std::size_t requiredCustomizationRecords = 0;
    std::uint32_t preferredPoliceCarKey = kUnusedCarRecord;
    std::size_t preferredPoliceFleetIndex = 0;
    bool hasPreferredPoliceCar = false;
    bool currentCarIsUnlockedPolice = false;
    const auto& fleet = g_pGame->pCareer->pFleet->Vehicles();
    for (std::size_t fleetIndex = 0; fleetIndex < fleet.size(); ++fleetIndex)
    {
        const auto& vehicle = fleet[fleetIndex];
        const bool isUnlocked = g_pGame->pCareer->pFleet->IsUnlocked(result.currentBin, vehicle);
        if (isUnlocked)
        {
            ++result.unlocked;
        }
        FleetModelIdentity model{};
        if (!ResolveFleetModel(vehicle.modelName, model))
        {
            if (isUnlocked)
            {
                ++result.unsupported;
                result.unsupportedVehicleMask |= VehicleBit(fleetIndex);
            }
            continue;
        }
        const auto sourceKey = model.sourceKey;
        const auto identityA = model.identityA;
        const auto identityB = model.identityB;
        auto* existingCareerRecord = records.FindCareerVehicle(identityA, identityB, sourceKey);
        allPoliceRecords[fleetIndex] = existingCareerRecord;
        if (!isUnlocked)
        {
            continue;
        }
        if (existingCareerRecord)
        {
            existingCareerRecords[fleetIndex] = existingCareerRecord;
            const std::uint32_t existingKey = game::Field<const std::uint32_t>(
                existingCareerRecord,
                game::layout::FECarRecordKey
            );
            preferredPoliceCarKey = existingKey;
            preferredPoliceFleetIndex = fleetIndex;
            hasPreferredPoliceCar = true;
            if (existingKey == currentCar)
            {
                currentCarIsUnlockedPolice = true;
            }
            ++result.alreadyIssued;
            result.existingVehicleMask |= VehicleBit(fleetIndex);
            continue;
        }
        // Unlocking only grants purchase eligibility. Package startup and
        // branch entry issue the starter, never the entire unlocked fleet.
        if (fleetIndex != 0u && fleetIndex != purchaseIndex)
        {
            continue;
        }
        FleetCandidate& candidate = candidates[candidateCount++];
        candidate.fleetIndex = fleetIndex;
        candidate.sourceKey = sourceKey;
        candidate.identityA = identityA;
        candidate.identityB = identityB;
        candidate.hasSourceRecord = records.HasSource(sourceKey);
        ++requiredCarRecords;
        ++requiredCustomizationRecords;
        if (!candidate.hasSourceRecord)
        {
            ++requiredCarRecords;
        }
    }

    // Preserve the actual racer selection before isolating the Police Career
    // list. Repeated GarageMain/Car_Select startups while already in Police
    // Career must not overwrite it with the service-car selection.
    auto* const currentRecord = records.FindCarRecordByKey(currentCar);
    if (records.IsCareerVehicleRecord(currentRecord) && !ContainsRecord(allPoliceRecords, currentRecord))
    {
        m_lastCivilianCar = currentCar;
    }
    else if (currentCarIsUnlockedPolice)
    {
        m_lastPoliceCar = currentCar;
    }
    if (m_lastPoliceCar != kUnusedCarRecord)
    {
        for (std::size_t fleetIndex = 0; fleetIndex < existingCareerRecords.size(); ++fleetIndex)
        {
            auto* record = existingCareerRecords[fleetIndex];
            if (record && game::Field<const std::uint32_t>(record, game::layout::FECarRecordKey) == m_lastPoliceCar)
            {
                preferredPoliceCarKey = m_lastPoliceCar;
                preferredPoliceFleetIndex = fleetIndex;
                hasPreferredPoliceCar = true;
                break;
            }
        }
    }
    auto* const rememberedCivilian = records.FindCarRecordByKey(m_lastCivilianCar);
    if (!records.IsCareerVehicleRecord(rememberedCivilian) || ContainsRecord(allPoliceRecords, rememberedCivilian))
    {
        m_lastCivilianCar = kUnusedCarRecord;
    }
    result.racerCar = m_lastCivilianCar;
    result.serviceCar = m_lastPoliceCar;

    if (candidateCount > 0 && (records.FreeCareerRecordCount() < candidateCount || records.FreeCarRecordCount() <
                               requiredCarRecords || records.FreeCustomizationRecordCount() <
                               requiredCustomizationRecords))
    {
        result.garageCapacityBlocked = true;
        // Do not issue a partial promotion fleet, but still restore and select
        // any service cars which are already present in the profile.
        candidateCount = 0;
    }

    bool needsVisibilityRestore = false;
    for (auto* record : existingCareerRecords)
    {
        if (record && (game::Field<const std::uint32_t>(record, game::layout::FECarRecordFilterBits) & kCareerRecordBit)
            == 0)
        {
            needsVisibilityRestore = true;
            break;
        }
    }
    bool needsCivilianHide = false;
    for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
    {
        auto* record = records.CarRecord(index);
        if (records.IsCarRecordUsed(index) && records.IsCareerVehicleVisible(record) && !ContainsRecord(
                allPoliceRecords,
                record
            ))
        {
            needsCivilianHide = true;
            break;
        }
    }
    const bool needsPoliceSelection = !currentCarIsUnlockedPolice && (hasPreferredPoliceCar || candidateCount > 0);
    if (candidateCount == 0 && !needsVisibilityRestore && !needsCivilianHide && !needsPoliceSelection)
    {
        SelectCurrentCar(frontendDatabase, userProfile, result.selectedCar);
        result.racerCar = m_lastCivilianCar;
        result.serviceCar = m_lastPoliceCar;
        return result;
    }

    // GarageMain normally captures this baseline later in its startup.  The
    // native method is idempotent while a baseline exists, so taking it now
    // makes the issued cars part of the normal dirty/save path while still
    // letting Car_Select or GarageMain build its list from the updated
    // database.
    captureCarStable(frontendDatabase);

    for (auto* record : existingCareerRecords)
    {
        records.SetCareerVehicleVisible(record, true);
    }

    for (std::size_t index = 0; index < candidateCount; ++index)
    {
        const FleetCandidate& candidate = candidates[index];
        const std::uint32_t vehicleBit = VehicleBit(candidate.fleetIndex);
        if (!EnsureModelSource(records, {candidate.identityA, candidate.identityB, candidate.sourceKey}))
        {
            ++result.failed;
            result.failedVehicleMask |= vehicleBit;
            continue;
        }
        auto* careerRecord = static_cast<std::uint8_t*>(createCareer(playerCarDatabase, candidate.sourceKey));
        if (careerRecord)
        {
            allPoliceRecords[candidate.fleetIndex] = careerRecord;
            ++result.issued;
            result.issuedVehicleMask |= vehicleBit;
            if (g_pGame->pPlatform->pMemory->IsReadable(
                    careerRecord,
                    game::layout::FECarRecordKey + sizeof(std::uint32_t)
                ) && (!hasPreferredPoliceCar || candidate.fleetIndex >= preferredPoliceFleetIndex))
            {
                preferredPoliceCarKey = game::Field<const std::uint32_t>(careerRecord, game::layout::FECarRecordKey);
                preferredPoliceFleetIndex = candidate.fleetIndex;
                hasPreferredPoliceCar = true;
            }
        }
        else
        {
            ++result.failed;
            result.failedVehicleMask |= vehicleBit;
        }
    }
    // Police Career owns an isolated car list. Hide every career vehicle that
    // is not one of the service records before the stock package builds its
    // carousel.
    for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
    {
        auto* record = records.CarRecord(index);
        if (!records.IsCarRecordUsed(index) || !records.IsCareerVehicleRecord(record) || ContainsRecord(
                allPoliceRecords,
                record
            ))
        {
            continue;
        }
        if (!records.IsCareerVehicleVisible(record))
        {
            ++result.civilianAlreadyHidden;
            continue;
        }
        records.SetCareerVehicleVisible(record, false);
        ++result.civilianHidden;
    }
    // Switching from ordinary Career leaves its civilian car in the shared
    // profile field. Select the most advanced unlocked service car unless an
    // unlocked police car is already current.
    if (!currentCarIsUnlockedPolice && hasPreferredPoliceCar && preferredPoliceCarKey != kUnusedCarRecord)
    {
        SelectCurrentCar(frontendDatabase, userProfile, preferredPoliceCarKey);
        result.selectedCar = preferredPoliceCarKey;
        result.serviceVehicleSelected = true;
    }
    SelectCurrentCar(frontendDatabase, userProfile, result.selectedCar);
    if (result.selectedCar != kUnusedCarRecord && (result.serviceVehicleSelected || currentCarIsUnlockedPolice))
    {
        m_lastPoliceCar = result.selectedCar;
    }
    result.racerCar = m_lastCivilianCar;
    result.serviceCar = m_lastPoliceCar;
    return result;
}

std::array<std::uint32_t, kPoliceFleetVehicleCount> CFrontendCareer::PreparePoliceDealerCatalog()
{
    std::array<std::uint32_t, kPoliceFleetVehicleCount> keys{};
    keys.fill(kUnusedCarRecord);
    const auto context = ResolveCareerCarContext();
    if (!context.userProfile)
    {
        return keys;
    }
    auto* profile = context.userProfile;
    auto* database = profile + game::layout::UserProfilePlayerCarDatabase;
    const PlayerCarDatabaseView records(database);
    using Capture = void(CPA_THISCALL*)(void*);
    const auto capture = reinterpret_cast<Capture>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::CaptureCarStable
    ));
    if (!g_pGame->pPlatform->pMemory->IsExecutableAddress(reinterpret_cast<void*>(capture)))
    {
        return keys;
    }
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        FleetModelIdentity model{};
        if (!ResolveFleetModel(g_pGame->pCareer->pFleet->Vehicles()[i].modelName, model))
        {
            continue;
        }
        if (!records.HasSource(model.sourceKey))
        {
            if (!records.FreeCarRecordCount())
            {
                continue;
            }
            capture(context.frontendDatabase);
        }
        if (EnsureModelSource(records, model))
        {
            keys[i] = model.sourceKey;
        }
    }
    return keys;
}

std::size_t CFrontendCareer::PoliceVehicleIndex(std::uint32_t carKey)
{
    constexpr auto missing = static_cast<std::size_t>(-1);
    const auto context = ResolveCareerCarContext();
    if (!context.userProfile)
    {
        return missing;
    }
    auto* profile = context.userProfile;
    const PlayerCarDatabaseView records(profile + game::layout::UserProfilePlayerCarDatabase);
    auto* record = records.FindCarRecordByKey(carKey);
    if (!record)
    {
        return missing;
    }
    for (std::size_t i = 0; i < g_pGame->pCareer->pFleet->Vehicles().size(); ++i)
    {
        FleetModelIdentity model{};
        if (!ResolveFleetModel(g_pGame->pCareer->pFleet->Vehicles()[i].modelName, model))
        {
            continue;
        }
        if (game::Field<std::uint32_t>(record, game::layout::FECarRecordIdentityA) == model.identityA && game::Field<
                std::uint32_t>(record, game::layout::FECarRecordIdentityB) == model.identityB)
        {
            return i;
        }
    }
    return missing;
}

PoliceFleetHideResult CFrontendCareer::HidePoliceFleetFromCareer(
    std::uint32_t nPreferredRacerCar,
    std::uint32_t nPreferredServiceCar
)
{
    PoliceFleetHideResult result{};

    const auto context = ResolveCareerCarContext();
    if (!context.userProfile)
    {
        result.profileUnavailable = true;
        return result;
    }
    auto* frontendDatabase = context.frontendDatabase;
    auto* userProfile = context.userProfile;

    using CaptureCarStableFn = void(CPA_THISCALL*)(void*);
    const auto captureCarStable = reinterpret_cast<CaptureCarStableFn>(g_pGame->pPlatform->pMemory->Rebase(
        game::address::function::CaptureCarStable
    ));
    if (!g_pGame->pPlatform->pMemory->IsExecutableAddress(reinterpret_cast<const void*>(captureCarStable)))
    {
        result.profileUnavailable = true;
        return result;
    }

    auto* playerCarDatabase = userProfile + game::layout::UserProfilePlayerCarDatabase;
    const PlayerCarDatabaseView records(playerCarDatabase);
    if (m_pScopedUserProfile != userProfile)
    {
        m_pScopedUserProfile = userProfile;
        m_lastCivilianCar = nPreferredRacerCar;
        m_lastPoliceCar = nPreferredServiceCar;
    }
    std::array<std::uint8_t*, kPoliceFleetVehicleCount> policeRecords{};
    const auto& fleet = g_pGame->pCareer->pFleet->Vehicles();
    for (std::size_t fleetIndex = 0; fleetIndex < fleet.size(); ++fleetIndex)
    {
        FleetModelIdentity model{};
        if (!ResolveFleetModel(fleet[fleetIndex].modelName, model))
        {
            ++result.unsupported;
            result.unsupportedVehicleMask |= VehicleBit(fleetIndex);
            continue;
        }
        policeRecords[fleetIndex] = records.FindCareerVehicle(model.identityA, model.identityB, model.sourceKey);
    }

    bool requiresMutation = false;
    const std::uint32_t currentCar = game::Field<const std::uint32_t>(userProfile, game::layout::UserProfileCurrentCar);
    result.previousCar = currentCar;
    result.selectedCar = currentCar;
    auto* const currentRecord = records.FindCarRecordByKey(currentCar);
    const bool currentCarIsPolice = ContainsRecord(policeRecords, currentRecord);
    if (currentCarIsPolice)
    {
        m_lastPoliceCar = currentCar;
    }
    else if (records.IsCareerVehicleRecord(currentRecord))
    {
        m_lastCivilianCar = currentCar;
    }
    auto* rememberedPolice = records.FindCarRecordByKey(m_lastPoliceCar);
    if (!ContainsRecord(policeRecords, rememberedPolice))
    {
        m_lastPoliceCar = kUnusedCarRecord;
    }
    for (std::size_t fleetIndex = 0; fleetIndex < policeRecords.size(); ++fleetIndex)
    {
        auto* record = policeRecords[fleetIndex];
        if (!record)
        {
            continue;
        }
        const std::uint32_t filter = game::Field<const std::uint32_t>(record, game::layout::FECarRecordFilterBits);
        if ((filter & kCareerRecordBit) == 0)
        {
            ++result.alreadyHidden;
            continue;
        }
        requiresMutation = true;
    }
    for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
    {
        auto* record = records.CarRecord(index);
        if (!records.IsCarRecordUsed(index) || !records.IsCareerVehicleRecord(record) || ContainsRecord(
                policeRecords,
                record
            ))
        {
            continue;
        }
        if (records.IsCareerVehicleVisible(record))
        {
            ++result.civilianAlreadyVisible;
        }
        else
        {
            requiresMutation = true;
        }
    }

    std::uint32_t civilianKey = kUnusedCarRecord;
    auto* rememberedCivilian = records.FindCarRecordByKey(m_lastCivilianCar);
    if (records.IsCareerVehicleRecord(rememberedCivilian) && !ContainsRecord(policeRecords, rememberedCivilian))
    {
        civilianKey = m_lastCivilianCar;
    }
    else
    {
        m_lastCivilianCar = kUnusedCarRecord;
    }
    const bool needsCivilianSelection = currentCarIsPolice || !records.IsCareerVehicleRecord(currentRecord) || !records.
                                        IsCareerVehicleVisible(currentRecord);
    requiresMutation = requiresMutation || needsCivilianSelection;
    if (!requiresMutation)
    {
        SelectCurrentCar(frontendDatabase, userProfile, result.selectedCar);
        result.racerCar = m_lastCivilianCar;
        result.serviceCar = m_lastPoliceCar;
        return result;
    }

    captureCarStable(frontendDatabase);
    // Restore all owned racer cars before the ordinary Career package builds
    // its list, including cars hidden by a Police Career session before this
    // ASI instance was started.
    for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
    {
        auto* record = records.CarRecord(index);
        if (!records.IsCarRecordUsed(index) || !records.IsCareerVehicleRecord(record) || ContainsRecord(
                policeRecords,
                record
            ) || records.IsCareerVehicleVisible(record))
        {
            continue;
        }
        records.SetCareerVehicleVisible(record, true);
        ++result.civilianRestored;
    }
    for (std::size_t fleetIndex = 0; fleetIndex < policeRecords.size(); ++fleetIndex)
    {
        auto* record = policeRecords[fleetIndex];
        if (!record || (game::Field<const std::uint32_t>(record, game::layout::FECarRecordFilterBits) &
                        kCareerRecordBit) == 0)
        {
            continue;
        }
        records.SetCareerVehicleVisible(record, false);
        ++result.hidden;
        result.hiddenVehicleMask |= VehicleBit(fleetIndex);
    }
    if (needsCivilianSelection)
    {
        if (civilianKey == kUnusedCarRecord)
        {
            civilianKey = records.FirstVisibleCareerVehicleKey(policeRecords);
        }
        if (civilianKey != kUnusedCarRecord)
        {
            SelectCurrentCar(frontendDatabase, userProfile, civilianKey);
            m_lastCivilianCar = civilianKey;
            result.selectedCar = civilianKey;
            result.civilianSelected = true;
        }
    }
    SelectCurrentCar(frontendDatabase, userProfile, result.selectedCar);
    result.racerCar = m_lastCivilianCar;
    result.serviceCar = m_lastPoliceCar;
    return result;
}
} // namespace cpa::career
