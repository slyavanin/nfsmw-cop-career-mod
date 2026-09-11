#include "career/frontend_career.hpp"
#include "nfs/mw05/constants.hpp"

#include <array>
#include <cstring>

#include "campaign/police_fleet.hpp"
#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::career {

namespace {

constexpr char kCareerGaragePackage[] = "GarageMain.fng";
constexpr char kCareerCarSelectPackage[] = "Car_Select.fng";
constexpr std::uint32_t kUnusedCarRecord = game::car_record::InvalidKey;
constexpr std::uint32_t kRecordCategoryMask = 0x000F0000u;
constexpr std::uint32_t kCareerRecordBit = 0x00000002u;
constexpr std::uint32_t kRecordSubtypeMask = 0x0000FFFFu;

bool SelectCurrentCar(
    std::uint8_t* frontendDatabase,
    std::uint8_t* userProfile,
    std::uint32_t carKey) {
    if (carKey == kUnusedCarRecord ||
        !GameMemory::IsReadable(
            frontendDatabase,
            game::layout::FrontendDatabaseMinimumReadableSize) ||
        !GameMemory::IsReadable(
            userProfile,
            game::layout::UserProfileCurrentCar +
                sizeof(std::uint32_t))) {
        return false;
    }

    const std::uint32_t activePlayer =
        game::Field<const std::uint32_t>(
            frontendDatabase,
            game::layout::FrontendDatabaseActivePlayer);
    if (activePlayer >=
        game::layout::FrontendDatabasePlayerCount) {
        return false;
    }
    const std::size_t activeCarOffset =
        game::layout::FrontendDatabasePlayerState +
        activePlayer *
            game::layout::FrontendDatabasePlayerStateStride +
        game::layout::FrontendDatabasePlayerStateCurrentCar;
    if (!GameMemory::IsReadable(
            frontendDatabase,
            activeCarOffset + sizeof(std::uint32_t))) {
        return false;
    }

    // Match the two writes made by the stock selector at speed.exe 0x57F620
    // and 0x57F632. The second location is the source used by frontend car
    // construction while no career race context is active.
    game::Field<std::uint32_t>(
        userProfile,
        game::layout::UserProfileCurrentCar) = carKey;
    game::Field<std::uint32_t>(
        frontendDatabase,
        activeCarOffset) = carKey;
    return true;
}

constexpr std::uint32_t VehicleBit(std::size_t index) {
    return 1u << index;
}

struct FleetCandidate final {
    const PoliceFleetVehicle* vehicle = nullptr;
    std::size_t fleetIndex = 0;
    std::uint32_t presetHash = 0;
    std::uint32_t identityA = 0;
    std::uint32_t identityB = 0;
    bool hasSourceRecord = false;
};

struct PlayerCarDatabaseView final {
    explicit PlayerCarDatabaseView(std::uint8_t* database)
        : database(database) {}

    std::uint8_t* CarRecord(std::size_t index) const {
        return database +
            game::layout::FEPlayerCarRecordOffset +
            index * game::layout::FEPlayerCarRecordStride;
    }

    bool IsCarRecordUsed(std::size_t index) const {
        return game::Field<const std::uint32_t>(
                   CarRecord(index),
                   game::layout::FECarRecordKey) !=
            kUnusedCarRecord;
    }

    bool IsCareerVehicleRecord(
        const std::uint8_t* record) const {
        if (!GameMemory::IsReadable(
                record,
                game::layout::FECarRecordFilterBits +
                    sizeof(std::uint32_t))) {
            return false;
        }
        const std::uint32_t filter =
            game::Field<const std::uint32_t>(
                record,
                game::layout::FECarRecordFilterBits);
        const std::uint32_t subtype =
            filter & kRecordSubtypeMask;
        return (filter & kRecordCategoryMask) != 0 &&
            (subtype == kCareerRecordBit || subtype == 0u);
    }

    bool IsCareerVehicleVisible(
        const std::uint8_t* record) const {
        return IsCareerVehicleRecord(record) &&
            (game::Field<const std::uint32_t>(
                 record,
                 game::layout::FECarRecordFilterBits) &
             kCareerRecordBit) != 0;
    }

    std::uint8_t* FindCarRecordByKey(
        std::uint32_t key) const {
        if (key == kUnusedCarRecord) return nullptr;
        for (std::size_t index = 0;
             index < game::layout::FEPlayerCarRecordCount;
             ++index) {
            auto* record = CarRecord(index);
            if (IsCarRecordUsed(index) &&
                game::Field<const std::uint32_t>(
                    record,
                    game::layout::FECarRecordKey) == key) {
                return record;
            }
        }
        return nullptr;
    }

    bool HasPreset(std::uint32_t presetHash) const {
        for (std::size_t index = 0;
             index < game::layout::FEPlayerCarRecordCount;
             ++index) {
            if (IsCarRecordUsed(index) &&
                game::Field<const std::uint32_t>(
                    CarRecord(index),
                    game::layout::FECarRecordKey) == presetHash) {
                return true;
            }
        }
        return false;
    }

    std::uint8_t* FindCareerVehicle(
        std::uint32_t identityA,
        std::uint32_t identityB,
        std::uint32_t presetHash) const {
        for (std::size_t index = 0;
             index < game::layout::FEPlayerCarRecordCount;
             ++index) {
            auto* record = CarRecord(index);
            if (!IsCarRecordUsed(index)) {
                continue;
            }
            if (game::Field<const std::uint32_t>(
                    record,
                    game::layout::FECarRecordIdentityA) != identityA ||
                game::Field<const std::uint32_t>(
                    record,
                    game::layout::FECarRecordIdentityB) != identityB ||
                game::Field<const std::uint32_t>(
                    record,
                    game::layout::FECarRecordKey) == presetHash) {
                continue;
            }
            const std::uint32_t filter =
                game::Field<const std::uint32_t>(
                    record,
                    game::layout::FECarRecordFilterBits);
            const std::uint32_t subtype =
                filter & kRecordSubtypeMask;
            if ((filter & kRecordCategoryMask) != 0 &&
                (subtype == kCareerRecordBit || subtype == 0u)) {
                return record;
            }
        }
        return nullptr;
    }

    void SetCareerVehicleVisible(
        std::uint8_t* record,
        bool visible) const {
        if (!record) return;
        auto& filter = game::Field<std::uint32_t>(
            record,
            game::layout::FECarRecordFilterBits);
        if (visible) {
            filter |= kCareerRecordBit;
        } else {
            filter &= ~kCareerRecordBit;
        }
    }

    std::uint32_t FirstVisibleCareerVehicleKey(
        const std::array<std::uint8_t*, kPoliceFleetVehicleCount>& excluded) const {
        for (std::size_t index = 0;
             index < game::layout::FEPlayerCarRecordCount;
             ++index) {
            const auto* record = CarRecord(index);
            if (!IsCarRecordUsed(index)) continue;
            bool isExcluded = false;
            for (const auto* excludedRecord : excluded) {
                if (record == excludedRecord) {
                    isExcluded = true;
                    break;
                }
            }
            if (!isExcluded &&
                IsCareerVehicleVisible(record)) {
                return game::Field<const std::uint32_t>(
                    record,
                    game::layout::FECarRecordKey);
            }
        }
        return kUnusedCarRecord;
    }

    std::size_t FreeCarRecordCount() const {
        std::size_t count = 0;
        for (std::size_t index = 0;
             index < game::layout::FEPlayerCarRecordCount;
             ++index) {
            if (!IsCarRecordUsed(index)) ++count;
        }
        return count;
    }

    std::size_t FreeCustomizationRecordCount() const {
        std::size_t count = 0;
        for (std::size_t index = 0;
             index < game::layout::FECustomizationRecordCount;
             ++index) {
            const std::size_t offset =
                game::layout::FECustomizationRecordOffset +
                index * game::layout::FECustomizationRecordStride +
                game::layout::FECustomizationRecordAllocation;
            if (game::Field<const std::uint8_t>(database, offset) ==
                game::car_record::InvalidIndex) {
                ++count;
            }
        }
        return count;
    }

    std::size_t FreeCareerRecordCount() const {
        std::size_t count = 0;
        for (std::size_t index = 0;
             index < game::layout::FECareerRecordCount;
             ++index) {
            const std::size_t offset =
                game::layout::FECareerRecordOffset +
                index * game::layout::FECareerRecordStride;
            if (game::Field<const std::uint8_t>(database, offset) ==
                game::car_record::InvalidIndex) {
                ++count;
            }
        }
        return count;
    }

    std::uint8_t* database = nullptr;
};

bool ContainsRecord(
    const std::array<std::uint8_t*, kPoliceFleetVehicleCount>& records,
    const std::uint8_t* record) {
    if (!record) return false;
    for (const auto* candidate : records) {
        if (candidate == record) return true;
    }
    return false;
}

}  // namespace

bool CFrontendCareer::IsCareerCarListPackage(
    const void* package) {
    if (!GameMemory::IsReadable(
            package,
            game::layout::FEPackageName + sizeof(void*))) {
        return false;
    }
    const auto* packageName =
        game::Field<const char* const>(
            package,
            game::layout::FEPackageName);
    if (!GameMemory::IsReadable(packageName, 1u)) {
        return false;
    }
    return (GameMemory::IsReadable(
                packageName,
                sizeof(kCareerGaragePackage)) &&
            lstrcmpiA(packageName, kCareerGaragePackage) == 0) ||
        (GameMemory::IsReadable(
             packageName,
             sizeof(kCareerCarSelectPackage)) &&
         lstrcmpiA(packageName, kCareerCarSelectPackage) == 0);
}

PoliceFleetIssueResult
CFrontendCareer::IssueUnlockedPoliceFleet(
    std::uint8_t nPoliceCareerBin,
    std::uint32_t nPreferredServiceCar,
    std::uint32_t nPreferredRacerCar,
    std::size_t purchaseIndex) {
    PoliceFleetIssueResult result{};

    auto** frontendDatabaseSlot =
        reinterpret_cast<std::uint8_t**>(
            GameMemory::Rebase(
                game::address::global::FrontendDatabase));
    if (!GameMemory::IsReadable(
            frontendDatabaseSlot,
            sizeof(*frontendDatabaseSlot))) {
        result.profileUnavailable = true;
        return result;
    }
    auto* frontendDatabase = *frontendDatabaseSlot;
    if (!GameMemory::IsReadable(
            frontendDatabase,
            game::layout::FrontendDatabaseMinimumReadableSize)) {
        result.profileUnavailable = true;
        return result;
    }

    auto* userProfile =
        game::Field<std::uint8_t*>(
            frontendDatabase,
            game::layout::FrontendDatabaseUserProfile);
    if (!GameMemory::IsReadable(
            userProfile,
            game::layout::UserProfilePlayerCarDatabase +
                game::layout::FEPlayerCarDatabaseSize)) {
        result.profileUnavailable = true;
        return result;
    }

    // Police progression belongs to the sidecar branch. Reading the native
    // CurrentBin here would silently mirror (and later overwrite) the racer's
    // Blacklist progress when both branches share one loaded player profile.
    result.currentBin = nPoliceCareerBin;
    if (!PoliceFleetProgression::IsValidCareerBin(
            result.currentBin)) {
        result.profileUnavailable = true;
        return result;
    }

    auto* playerCarDatabase =
        userProfile + game::layout::UserProfilePlayerCarDatabase;
    const PlayerCarDatabaseView records(playerCarDatabase);
    const std::uint32_t currentCar =
        game::Field<const std::uint32_t>(
            userProfile,
            game::layout::UserProfileCurrentCar);
    result.previousCar = currentCar;
    result.selectedCar = currentCar;
    if (m_pScopedUserProfile != userProfile) {
        m_pScopedUserProfile = userProfile;
        m_lastCivilianCar = nPreferredRacerCar;
        m_lastPoliceCar = nPreferredServiceCar;
    }

    using HashUpperFn =
        std::uint32_t(CPA_CDECL*)(const char*);
    using FindPresetFn =
        void*(CPA_CDECL*)(std::uint32_t);
    using CreatePresetFn =
        void*(CPA_THISCALL*)(void*, const char*);
    using CreateCareerFn =
        void*(CPA_THISCALL*)(void*, std::uint32_t);
    using CaptureCarStableFn =
        void(CPA_THISCALL*)(void*);

    const auto hashUpper =
        reinterpret_cast<HashUpperFn>(
            GameMemory::Rebase(
                game::address::function::FEHashUpper));
    const auto findPreset =
        reinterpret_cast<FindPresetFn>(
            GameMemory::Rebase(
                game::address::function::FindFEPresetCar));
    const auto createPreset =
        reinterpret_cast<CreatePresetFn>(
            GameMemory::Rebase(
                game::address::function::CreateNewPresetCar));
    const auto createCareer =
        reinterpret_cast<CreateCareerFn>(
            GameMemory::Rebase(
                game::address::function::CreateNewCareerCar));
    const auto captureCarStable =
        reinterpret_cast<CaptureCarStableFn>(
            GameMemory::Rebase(
                game::address::function::CaptureCarStable));
    if (!GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(hashUpper)) ||
        !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(findPreset)) ||
        !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(createPreset)) ||
        !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(createCareer)) ||
        !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(captureCarStable))) {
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
    const auto& fleet = PoliceFleetProgression::Vehicles();
    for (std::size_t fleetIndex = 0;
         fleetIndex < fleet.size();
         ++fleetIndex) {
        const auto& vehicle = fleet[fleetIndex];
        const bool isUnlocked =
            PoliceFleetProgression::IsUnlocked(
                result.currentBin,
                vehicle);
        if (isUnlocked) ++result.unlocked;
        const std::uint32_t presetHash =
            hashUpper(vehicle.presetName);
        const auto* preset = static_cast<const std::uint8_t*>(
            findPreset(presetHash));
        if (!GameMemory::IsReadable(
                preset,
                game::layout::FEPresetCarIdentityB +
                    sizeof(std::uint32_t))) {
            if (isUnlocked) {
                ++result.unsupported;
                result.unsupportedVehicleMask |=
                    VehicleBit(fleetIndex);
            }
            continue;
        }
        const std::uint32_t identityA =
            game::Field<const std::uint32_t>(
                preset,
                game::layout::FEPresetCarIdentityA);
        const std::uint32_t identityB =
            game::Field<const std::uint32_t>(
                preset,
                game::layout::FEPresetCarIdentityB);
        auto* existingCareerRecord =
            records.FindCareerVehicle(
                identityA, identityB, presetHash);
        allPoliceRecords[fleetIndex] =
            existingCareerRecord;
        if (!isUnlocked) continue;
        if (existingCareerRecord) {
            existingCareerRecords[fleetIndex] =
                existingCareerRecord;
            const std::uint32_t existingKey =
                game::Field<const std::uint32_t>(
                    existingCareerRecord,
                    game::layout::FECarRecordKey);
            preferredPoliceCarKey = existingKey;
            preferredPoliceFleetIndex = fleetIndex;
            hasPreferredPoliceCar = true;
            if (existingKey == currentCar) {
                currentCarIsUnlockedPolice = true;
            }
            ++result.alreadyIssued;
            result.existingVehicleMask |=
                VehicleBit(fleetIndex);
            continue;
        }
        // Unlocking only grants purchase eligibility. Package startup and
        // branch entry issue the starter, never the entire unlocked fleet.
        if (fleetIndex != 0u && fleetIndex != purchaseIndex) continue;
        FleetCandidate& candidate =
            candidates[candidateCount++];
        candidate.vehicle = &vehicle;
        candidate.fleetIndex = fleetIndex;
        candidate.presetHash = presetHash;
        candidate.identityA = identityA;
        candidate.identityB = identityB;
        candidate.hasSourceRecord =
            records.HasPreset(presetHash);
        ++requiredCarRecords;
        ++requiredCustomizationRecords;
        if (!candidate.hasSourceRecord) {
            ++requiredCarRecords;
            ++requiredCustomizationRecords;
        }
    }

    // Preserve the actual racer selection before isolating the Police Career
    // list. Repeated GarageMain/Car_Select startups while already in Police
    // Career must not overwrite it with the service-car selection.
    auto* const currentRecord =
        records.FindCarRecordByKey(currentCar);
    if (records.IsCareerVehicleRecord(currentRecord) &&
        !ContainsRecord(allPoliceRecords, currentRecord)) {
        m_lastCivilianCar = currentCar;
    } else if (currentCarIsUnlockedPolice) {
        m_lastPoliceCar = currentCar;
    }
    if (m_lastPoliceCar != kUnusedCarRecord) {
        for (std::size_t fleetIndex = 0;
             fleetIndex < existingCareerRecords.size();
             ++fleetIndex) {
            auto* record = existingCareerRecords[fleetIndex];
            if (record &&
                game::Field<const std::uint32_t>(
                    record,
                    game::layout::FECarRecordKey) ==
                    m_lastPoliceCar) {
                preferredPoliceCarKey = m_lastPoliceCar;
                preferredPoliceFleetIndex = fleetIndex;
                hasPreferredPoliceCar = true;
                break;
            }
        }
    }
    auto* const rememberedCivilian =
        records.FindCarRecordByKey(m_lastCivilianCar);
    if (!records.IsCareerVehicleRecord(rememberedCivilian) ||
        ContainsRecord(allPoliceRecords, rememberedCivilian)) {
        m_lastCivilianCar = kUnusedCarRecord;
    }
    result.racerCar = m_lastCivilianCar;
    result.serviceCar = m_lastPoliceCar;

    if (candidateCount > 0 &&
        (records.FreeCareerRecordCount() < candidateCount ||
        records.FreeCarRecordCount() < requiredCarRecords ||
        records.FreeCustomizationRecordCount() <
            requiredCustomizationRecords)) {
        result.garageCapacityBlocked = true;
        // Do not issue a partial promotion fleet, but still restore and select
        // any service cars which are already present in the profile.
        candidateCount = 0;
    }

    bool needsVisibilityRestore = false;
    for (auto* record : existingCareerRecords) {
        if (record &&
            (game::Field<const std::uint32_t>(
                 record,
                 game::layout::FECarRecordFilterBits) &
             kCareerRecordBit) == 0) {
            needsVisibilityRestore = true;
            break;
        }
    }
    bool needsCivilianHide = false;
    for (std::size_t index = 0;
         index < game::layout::FEPlayerCarRecordCount;
         ++index) {
        auto* record = records.CarRecord(index);
        if (records.IsCarRecordUsed(index) &&
            records.IsCareerVehicleVisible(record) &&
            !ContainsRecord(allPoliceRecords, record)) {
            needsCivilianHide = true;
            break;
        }
    }
    const bool needsPoliceSelection =
        !currentCarIsUnlockedPolice &&
        (hasPreferredPoliceCar || candidateCount > 0);
    if (candidateCount == 0 && !needsVisibilityRestore &&
        !needsCivilianHide &&
        !needsPoliceSelection) {
        SelectCurrentCar(
            frontendDatabase, userProfile,
            result.selectedCar);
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

    for (auto* record : existingCareerRecords) {
        records.SetCareerVehicleVisible(record, true);
    }

    for (std::size_t index = 0;
         index < candidateCount;
         ++index) {
        const FleetCandidate& candidate = candidates[index];
        const std::uint32_t vehicleBit =
            VehicleBit(candidate.fleetIndex);
        if (!candidate.hasSourceRecord &&
            !createPreset(
                playerCarDatabase,
                candidate.vehicle->presetName)) {
            ++result.failed;
            result.failedVehicleMask |= vehicleBit;
            continue;
        }
        auto* careerRecord = static_cast<std::uint8_t*>(
            createCareer(
                playerCarDatabase,
                candidate.presetHash));
        if (careerRecord) {
            allPoliceRecords[candidate.fleetIndex] =
                careerRecord;
            ++result.issued;
            result.issuedVehicleMask |= vehicleBit;
            if (GameMemory::IsReadable(
                    careerRecord,
                    game::layout::FECarRecordKey +
                        sizeof(std::uint32_t)) &&
                (!hasPreferredPoliceCar ||
                 candidate.fleetIndex >=
                     preferredPoliceFleetIndex)) {
                preferredPoliceCarKey =
                    game::Field<const std::uint32_t>(
                        careerRecord,
                        game::layout::FECarRecordKey);
                preferredPoliceFleetIndex =
                    candidate.fleetIndex;
                hasPreferredPoliceCar = true;
            }
        } else {
            ++result.failed;
            result.failedVehicleMask |= vehicleBit;
        }
    }
    // Police Career owns an isolated car list. Hide every career vehicle that
    // is not one of the service records before the stock package builds its
    // carousel.
    for (std::size_t index = 0;
         index < game::layout::FEPlayerCarRecordCount;
         ++index) {
        auto* record = records.CarRecord(index);
        if (!records.IsCarRecordUsed(index) ||
            !records.IsCareerVehicleRecord(record) ||
            ContainsRecord(allPoliceRecords, record)) {
            continue;
        }
        if (!records.IsCareerVehicleVisible(record)) {
            ++result.civilianAlreadyHidden;
            continue;
        }
        records.SetCareerVehicleVisible(record, false);
        ++result.civilianHidden;
    }
    // Switching from ordinary Career leaves its civilian car in the shared
    // profile field. Select the most advanced unlocked service car unless an
    // unlocked police car is already current.
    if (!currentCarIsUnlockedPolice &&
        hasPreferredPoliceCar &&
        preferredPoliceCarKey != kUnusedCarRecord) {
        SelectCurrentCar(
            frontendDatabase, userProfile,
            preferredPoliceCarKey);
        result.selectedCar = preferredPoliceCarKey;
        result.serviceVehicleSelected = true;
    }
    SelectCurrentCar(
        frontendDatabase, userProfile,
        result.selectedCar);
    if (result.selectedCar != kUnusedCarRecord &&
        (result.serviceVehicleSelected ||
         currentCarIsUnlockedPolice)) {
        m_lastPoliceCar = result.selectedCar;
    }
    result.racerCar = m_lastCivilianCar;
    result.serviceCar = m_lastPoliceCar;
    return result;
}

PoliceFleetHideResult
CFrontendCareer::HidePoliceFleetFromCareer(
    std::uint32_t nPreferredRacerCar,
    std::uint32_t nPreferredServiceCar) {
    PoliceFleetHideResult result{};

    auto** frontendDatabaseSlot =
        reinterpret_cast<std::uint8_t**>(
            GameMemory::Rebase(
                game::address::global::FrontendDatabase));
    if (!GameMemory::IsReadable(
            frontendDatabaseSlot,
            sizeof(*frontendDatabaseSlot))) {
        result.profileUnavailable = true;
        return result;
    }
    auto* frontendDatabase = *frontendDatabaseSlot;
    if (!GameMemory::IsReadable(
            frontendDatabase,
            game::layout::FrontendDatabaseMinimumReadableSize)) {
        result.profileUnavailable = true;
        return result;
    }
    auto* userProfile =
        game::Field<std::uint8_t*>(
            frontendDatabase,
            game::layout::FrontendDatabaseUserProfile);
    if (!GameMemory::IsReadable(
            userProfile,
            game::layout::UserProfilePlayerCarDatabase +
                game::layout::FEPlayerCarDatabaseSize)) {
        result.profileUnavailable = true;
        return result;
    }

    using HashUpperFn =
        std::uint32_t(CPA_CDECL*)(const char*);
    using FindPresetFn =
        void*(CPA_CDECL*)(std::uint32_t);
    using CaptureCarStableFn =
        void(CPA_THISCALL*)(void*);
    const auto hashUpper =
        reinterpret_cast<HashUpperFn>(
            GameMemory::Rebase(
                game::address::function::FEHashUpper));
    const auto findPreset =
        reinterpret_cast<FindPresetFn>(
            GameMemory::Rebase(
                game::address::function::FindFEPresetCar));
    const auto captureCarStable =
        reinterpret_cast<CaptureCarStableFn>(
            GameMemory::Rebase(
                game::address::function::CaptureCarStable));
    if (!GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(hashUpper)) ||
        !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(findPreset)) ||
        !GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(captureCarStable))) {
        result.profileUnavailable = true;
        return result;
    }

    auto* playerCarDatabase =
        userProfile + game::layout::UserProfilePlayerCarDatabase;
    const PlayerCarDatabaseView records(playerCarDatabase);
    if (m_pScopedUserProfile != userProfile) {
        m_pScopedUserProfile = userProfile;
        m_lastCivilianCar = nPreferredRacerCar;
        m_lastPoliceCar = nPreferredServiceCar;
    }
    std::array<std::uint8_t*, kPoliceFleetVehicleCount> policeRecords{};
    const auto& fleet = PoliceFleetProgression::Vehicles();
    for (std::size_t fleetIndex = 0;
         fleetIndex < fleet.size();
         ++fleetIndex) {
        const std::uint32_t presetHash =
            hashUpper(fleet[fleetIndex].presetName);
        const auto* preset = static_cast<const std::uint8_t*>(
            findPreset(presetHash));
        if (!GameMemory::IsReadable(
                preset,
                game::layout::FEPresetCarIdentityB +
                    sizeof(std::uint32_t))) {
            ++result.unsupported;
            result.unsupportedVehicleMask |=
                VehicleBit(fleetIndex);
            continue;
        }
        policeRecords[fleetIndex] =
            records.FindCareerVehicle(
                game::Field<const std::uint32_t>(
                    preset,
                    game::layout::FEPresetCarIdentityA),
                game::Field<const std::uint32_t>(
                    preset,
                    game::layout::FEPresetCarIdentityB),
                presetHash);
    }

    bool requiresMutation = false;
    const std::uint32_t currentCar =
        game::Field<const std::uint32_t>(
            userProfile,
            game::layout::UserProfileCurrentCar);
    result.previousCar = currentCar;
    result.selectedCar = currentCar;
    auto* const currentRecord =
        records.FindCarRecordByKey(currentCar);
    const bool currentCarIsPolice =
        ContainsRecord(policeRecords, currentRecord);
    if (currentCarIsPolice) {
        m_lastPoliceCar = currentCar;
    } else if (records.IsCareerVehicleRecord(currentRecord)) {
        m_lastCivilianCar = currentCar;
    }
    auto* rememberedPolice =
        records.FindCarRecordByKey(m_lastPoliceCar);
    if (!ContainsRecord(policeRecords, rememberedPolice)) {
        m_lastPoliceCar = kUnusedCarRecord;
    }
    for (std::size_t fleetIndex = 0;
         fleetIndex < policeRecords.size();
         ++fleetIndex) {
        auto* record = policeRecords[fleetIndex];
        if (!record) continue;
        const std::uint32_t filter =
            game::Field<const std::uint32_t>(
                record,
                game::layout::FECarRecordFilterBits);
        if ((filter & kCareerRecordBit) == 0) {
            ++result.alreadyHidden;
            continue;
        }
        requiresMutation = true;
    }
    for (std::size_t index = 0;
         index < game::layout::FEPlayerCarRecordCount;
         ++index) {
        auto* record = records.CarRecord(index);
        if (!records.IsCarRecordUsed(index) ||
            !records.IsCareerVehicleRecord(record) ||
            ContainsRecord(policeRecords, record)) {
            continue;
        }
        if (records.IsCareerVehicleVisible(record)) {
            ++result.civilianAlreadyVisible;
        } else {
            requiresMutation = true;
        }
    }

    std::uint32_t civilianKey = kUnusedCarRecord;
    auto* rememberedCivilian =
        records.FindCarRecordByKey(m_lastCivilianCar);
    if (records.IsCareerVehicleRecord(rememberedCivilian) &&
        !ContainsRecord(policeRecords, rememberedCivilian)) {
        civilianKey = m_lastCivilianCar;
    } else {
        m_lastCivilianCar = kUnusedCarRecord;
    }
    const bool needsCivilianSelection =
        currentCarIsPolice ||
        !records.IsCareerVehicleRecord(currentRecord) ||
        !records.IsCareerVehicleVisible(currentRecord);
    requiresMutation =
        requiresMutation || needsCivilianSelection;
    if (!requiresMutation) {
        SelectCurrentCar(
            frontendDatabase, userProfile,
            result.selectedCar);
        result.racerCar = m_lastCivilianCar;
        result.serviceCar = m_lastPoliceCar;
        return result;
    }

    captureCarStable(frontendDatabase);
    // Restore all owned racer cars before the ordinary Career package builds
    // its list, including cars hidden by a Police Career session before this
    // ASI instance was started.
    for (std::size_t index = 0;
         index < game::layout::FEPlayerCarRecordCount;
         ++index) {
        auto* record = records.CarRecord(index);
        if (!records.IsCarRecordUsed(index) ||
            !records.IsCareerVehicleRecord(record) ||
            ContainsRecord(policeRecords, record) ||
            records.IsCareerVehicleVisible(record)) {
            continue;
        }
        records.SetCareerVehicleVisible(record, true);
        ++result.civilianRestored;
    }
    for (std::size_t fleetIndex = 0;
         fleetIndex < policeRecords.size();
         ++fleetIndex) {
        auto* record = policeRecords[fleetIndex];
        if (!record ||
            (game::Field<const std::uint32_t>(
                 record,
                 game::layout::FECarRecordFilterBits) &
             kCareerRecordBit) == 0) {
            continue;
        }
        records.SetCareerVehicleVisible(record, false);
        ++result.hidden;
        result.hiddenVehicleMask |= VehicleBit(fleetIndex);
    }
    if (needsCivilianSelection) {
        if (civilianKey == kUnusedCarRecord) {
            civilianKey =
                records.FirstVisibleCareerVehicleKey(
                    policeRecords);
        }
        if (civilianKey != kUnusedCarRecord) {
            SelectCurrentCar(
                frontendDatabase, userProfile,
                civilianKey);
            m_lastCivilianCar = civilianKey;
            result.selectedCar = civilianKey;
            result.civilianSelected = true;
        }
    }
    SelectCurrentCar(
        frontendDatabase, userProfile,
        result.selectedCar);
    result.racerCar = m_lastCivilianCar;
    result.serviceCar = m_lastPoliceCar;
    return result;
}

std::array<std::uint32_t, kPoliceFleetVehicleCount>
CFrontendCareer::PreparePoliceDealerCatalog() {
    std::array<std::uint32_t, kPoliceFleetVehicleCount> keys{};
    keys.fill(kUnusedCarRecord);
    auto** slot = reinterpret_cast<std::uint8_t**>(GameMemory::Rebase(
        game::address::global::FrontendDatabase));
    if (!GameMemory::IsReadable(slot) ||
        !GameMemory::IsReadable(*slot,
            game::layout::FrontendDatabaseMinimumReadableSize)) return keys;
    auto* profile = game::Field<std::uint8_t*>(*slot,
        game::layout::FrontendDatabaseUserProfile);
    if (!GameMemory::IsReadable(profile,
        game::layout::UserProfilePlayerCarDatabase +
        game::layout::FEPlayerCarDatabaseSize)) return keys;
    auto* database = profile + game::layout::UserProfilePlayerCarDatabase;
    const PlayerCarDatabaseView records(database);
    using Hash = std::uint32_t(CPA_CDECL*)(const char*);
    using Find = void*(CPA_CDECL*)(std::uint32_t);
    using Create = void*(CPA_THISCALL*)(void*, const char*);
    using Capture = void(CPA_THISCALL*)(void*);
    const auto hash = reinterpret_cast<Hash>(GameMemory::Rebase(
        game::address::function::FEHashUpper));
    const auto find = reinterpret_cast<Find>(GameMemory::Rebase(
        game::address::function::FindFEPresetCar));
    const auto create = reinterpret_cast<Create>(GameMemory::Rebase(
        game::address::function::CreateNewPresetCar));
    const auto capture = reinterpret_cast<Capture>(GameMemory::Rebase(
        game::address::function::CaptureCarStable));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<void*>(hash)) ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(find)) ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(create)) ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(capture)))
        return keys;
    for (std::size_t i = 0; i < keys.size(); ++i) {
        const auto* name = PoliceFleetProgression::Vehicles()[i].presetName;
        const auto key = hash(name);
        if (!find(key)) continue;
        if (!records.HasPreset(key)) {
            if (!records.FreeCarRecordCount() ||
                !records.FreeCustomizationRecordCount()) continue;
            capture(*slot);
            if (!create(database, name)) continue;
        }
        if (records.HasPreset(key)) keys[i] = key;
    }
    return keys;
}

std::size_t CFrontendCareer::PoliceVehicleIndex(std::uint32_t carKey) {
    constexpr auto missing = static_cast<std::size_t>(-1);
    auto** slot = reinterpret_cast<std::uint8_t**>(GameMemory::Rebase(
        game::address::global::FrontendDatabase));
    if (!GameMemory::IsReadable(slot) ||
        !GameMemory::IsReadable(*slot,
            game::layout::FrontendDatabaseMinimumReadableSize)) return missing;
    auto* profile = game::Field<std::uint8_t*>(*slot,
        game::layout::FrontendDatabaseUserProfile);
    if (!GameMemory::IsReadable(profile,
        game::layout::UserProfilePlayerCarDatabase +
        game::layout::FEPlayerCarDatabaseSize)) return missing;
    const PlayerCarDatabaseView records(
        profile + game::layout::UserProfilePlayerCarDatabase);
    auto* record = records.FindCarRecordByKey(carKey);
    if (!record) return missing;
    using Hash = std::uint32_t(CPA_CDECL*)(const char*);
    using Find = const std::uint8_t*(CPA_CDECL*)(std::uint32_t);
    const auto hash = reinterpret_cast<Hash>(GameMemory::Rebase(
        game::address::function::FEHashUpper));
    const auto find = reinterpret_cast<Find>(GameMemory::Rebase(
        game::address::function::FindFEPresetCar));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<void*>(hash)) ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(find)))
        return missing;
    for (std::size_t i = 0; i < PoliceFleetProgression::Vehicles().size(); ++i) {
        const auto key = hash(PoliceFleetProgression::Vehicles()[i].presetName);
        if (key == carKey) return i;
        const auto* preset = find(key);
        if (!GameMemory::IsReadable(preset,
            game::layout::FEPresetCarIdentityB + sizeof(std::uint32_t))) continue;
        if (record == records.FindCareerVehicle(
            game::Field<const std::uint32_t>(preset, game::layout::FEPresetCarIdentityA),
            game::Field<const std::uint32_t>(preset, game::layout::FEPresetCarIdentityB),
            key)) return i;
    }
    return missing;
}

}  // namespace cpa::career
