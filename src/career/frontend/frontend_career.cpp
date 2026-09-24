#include "career/frontend/frontend_career.hpp"
#include "game/game.hpp"
#include "platform/mw05/constants.hpp"
#include "career/player_car_database.hpp"
#include "frontend/feng_package.hpp"
#include "frontend/frontend_database.hpp"

#include <array>
#include <cstring>
#include <cstdio>
#include <cctype>

#include "career/police_fleet.hpp"
#include "vehicle/customization/car_model_attributes.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::career
{
using nfs::PlayerCarDatabaseView;
using nfs::CarRecordView;
using nfs::CareerCarContext;

namespace
{
constexpr char kCareerGaragePackage[] = "GarageMain.fng";
constexpr char kCareerCarSelectPackage[] = "Car_Select.fng";
constexpr std::uint32_t kUnusedCarRecord = game::car_record::InvalidKey;
static_assert(game::layout::FECarRecordIdentityA == 4 && game::layout::FECarRecordIdentityB == 8);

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

struct FleetModelIdentity
{
    std::uint32_t identityA = 0; // ecar collection
    std::uint32_t identityB = 0; // pvehicle collection
    std::uint32_t sourceKey = kUnusedCarRecord;
};

bool ResolveFleetModel(const char* model, FleetModelIdentity& result)
{
    if (!nfs::CarModelAttributes::IsAvailable())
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

    char lower[64]{};
    if (!model || std::strlen(model) >= sizeof(lower))
    {
        return false;
    }
    for (std::size_t i = 0; model[i]; ++i)
    {
        lower[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(model[i])));
    }
    const bool valid = nfs::CarModelAttributes::Resolve(lower, result.identityA, result.identityB);
    char sourceName[80]{};
    std::snprintf(sourceName, sizeof(sourceName), "cpa_model_%s", lower);
    result.sourceKey = nfs::CarModelAttributes::HashName(sourceName);
    if (!valid || (result.sourceKey == kUnusedCarRecord || result.sourceKey < PlayerCarDatabaseView::Capacity()))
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

bool ContainsRecord(
    const std::array<native::FECarRecord*, kPoliceFleetVehicleCount>& records,
    const native::FECarRecord* record
)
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

// Valid only during IssueUnlockedPoliceFleet; no native view survives the call.
struct CFrontendCareer::FleetUpdatePlan
{
    std::array<FleetCandidate, kPoliceFleetVehicleCount> candidates{};
    std::array<native::FECarRecord*, kPoliceFleetVehicleCount> existingCareerRecords{};
    std::array<native::FECarRecord*, kPoliceFleetVehicleCount> allPoliceRecords{};
    std::size_t candidateCount = 0;
    std::size_t requiredCarRecords = 0;
    std::size_t requiredCustomizationRecords = 0;
    std::uint32_t preferredPoliceCarKey = kUnusedCarRecord;
    std::size_t preferredPoliceFleetIndex = 0;
    bool hasPreferredPoliceCar = false;
    bool currentCarIsUnlockedPolice = false;
    bool currentCarAllowed = false;
    bool rememberedUndercover = false;
    bool needsVisibilityRestore = false;
    bool needsCivilianRestore = false;
    bool keepCurrentService = false;
    bool needsPoliceSelection = false;
};

bool CFrontendCareer::IsCareerCarListPackage(const void* package)
{
    return nfs::CFEngPackage(kCareerGaragePackage).MatchesNativePackage(package) || nfs::CFEngPackage(
               kCareerCarSelectPackage
           ).MatchesNativePackage(package);
}

PoliceFleetIssueResult CFrontendCareer::IssueUnlockedPoliceFleet(
    std::uint8_t nPoliceCareerBin,
    std::uint32_t nPreferredServiceCar,
    std::uint32_t nPreferredRacerCar,
    std::size_t purchaseIndex
)
{
    PoliceFleetIssueResult result{};

    const auto context = CareerCarContext::Resolve();
    if (!context.userProfile)
    {
        result.profileUnavailable = true;
        return result;
    }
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

    auto* playerCarDatabase = nfs::UserProfileView(userProfile).GetCars().GetNativeObject();
    if (!playerCarDatabase)
    {
        result.profileUnavailable = true;
        return result;
    }
    const PlayerCarDatabaseView records(playerCarDatabase);
    std::uint32_t currentCar = kUnusedCarRecord;
    nfs::UserProfileView(userProfile).ReadCurrentCar(currentCar);
    result.previousCar = currentCar;
    result.selectedCar = currentCar;
    const auto profileIdentity = g_pGame->pCareer->PoliceCareerProfile().ActiveIdentity();
    if (m_pScopedUserProfile != userProfile || m_profileIdentity != profileIdentity)
    {
        m_pScopedUserProfile = userProfile;
        m_profileIdentity = profileIdentity;
        m_lastCivilianCar = nPreferredRacerCar;
        m_lastPoliceCar = nPreferredServiceCar;
        m_policeBranchActive = false;
    }

    if (!PlayerCarDatabaseView::CanCreateCareerCar() || !CareerCarContext::CanCaptureCarStable())
    {
        result.profileUnavailable = true;
        return result;
    }

    auto plan = BuildFleetUpdatePlan(records, currentCar, purchaseIndex, result);
    if (plan.candidateCount == 0 && !plan.needsVisibilityRestore && !plan.needsCivilianRestore
        && !plan.needsPoliceSelection)
    {
        context.SelectCurrentCar(result.selectedCar);
        if (plan.currentCarAllowed)
        {
            m_lastPoliceCar = currentCar;
        }
        m_policeBranchActive = true;
        result.racerCar = m_lastCivilianCar;
        result.serviceCar = m_lastPoliceCar;
        return result;
    }

    ApplyFleetUpdatePlan(context, records, plan, result);
    SelectServiceVehicle(context, plan, result);
    return result;
}

CFrontendCareer::FleetUpdatePlan CFrontendCareer::BuildFleetUpdatePlan(
    const PlayerCarDatabaseView& records,
    std::uint32_t currentCar,
    std::size_t purchaseIndex,
    PoliceFleetIssueResult& result)
{
    FleetUpdatePlan plan;
    InspectFleetRecords(records, currentCar, purchaseIndex, plan, result);
    PlanServiceVehicleSelection(records, currentCar, plan, result);
    RestrictFleetCreationToCapacity(records, plan, result);
    PlanFleetRestoration(records, plan);
    return plan;
}

void CFrontendCareer::InspectFleetRecords(
    const PlayerCarDatabaseView& records,
    std::uint32_t currentCar,
    std::size_t purchaseIndex,
    FleetUpdatePlan& plan,
    PoliceFleetIssueResult& result)
{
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
        plan.allPoliceRecords[fleetIndex] = existingCareerRecord;
        if (!isUnlocked)
        {
            continue;
        }
        if (existingCareerRecord)
        {
            plan.existingCareerRecords[fleetIndex] = existingCareerRecord;
            const std::uint32_t existingKey = CarRecordView(existingCareerRecord).GetKey();
            plan.preferredPoliceCarKey = existingKey;
            plan.preferredPoliceFleetIndex = fleetIndex;
            plan.hasPreferredPoliceCar = true;
            if (existingKey == currentCar)
            {
                plan.currentCarIsUnlockedPolice = true;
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
        FleetCandidate& candidate = plan.candidates[plan.candidateCount++];
        candidate.fleetIndex = fleetIndex;
        candidate.sourceKey = sourceKey;
        candidate.identityA = identityA;
        candidate.identityB = identityB;
        candidate.hasSourceRecord = records.HasSource(sourceKey);
        ++plan.requiredCarRecords;
        ++plan.requiredCustomizationRecords;
        if (!candidate.hasSourceRecord)
        {
            ++plan.requiredCarRecords;
        }
    }
}

void CFrontendCareer::PlanServiceVehicleSelection(
    const PlayerCarDatabaseView& records,
    std::uint32_t currentCar,
    FleetUpdatePlan& plan,
    PoliceFleetIssueResult& result)
{
    // Selection belongs to the branch, not the model. An owned civilian car
    // can be the service selection without replacing the racer's selection.
    auto* const currentRecord = records.FindCarRecordByKey(currentCar);
    const bool currentCarIsCivilian =
        records.IsCareerVehicleRecord(currentRecord) && !ContainsRecord(plan.allPoliceRecords, currentRecord);
    plan.currentCarAllowed = currentCarIsCivilian || plan.currentCarIsUnlockedPolice;
    if (!m_policeBranchActive && currentCarIsCivilian)
    {
        m_lastCivilianCar = currentCar;
    }
    else if (m_policeBranchActive && plan.currentCarAllowed)
    {
        m_lastPoliceCar = currentCar;
    }
    if (m_lastPoliceCar != kUnusedCarRecord)
    {
        for (std::size_t fleetIndex = 0; fleetIndex < plan.existingCareerRecords.size(); ++fleetIndex)
        {
            auto* record = plan.existingCareerRecords[fleetIndex];
            if (record && CarRecordView(record).GetKey() == m_lastPoliceCar)
            {
                plan.preferredPoliceCarKey = m_lastPoliceCar;
                plan.preferredPoliceFleetIndex = fleetIndex;
                plan.hasPreferredPoliceCar = true;
                break;
            }
        }
    }
    auto* rememberedService = records.FindCarRecordByKey(m_lastPoliceCar);
    plan.rememberedUndercover =
        records.IsCareerVehicleRecord(rememberedService) && !ContainsRecord(plan.allPoliceRecords, rememberedService);
    auto* const rememberedCivilian = records.FindCarRecordByKey(m_lastCivilianCar);
    if (!records.IsCareerVehicleRecord(rememberedCivilian) || ContainsRecord(plan.allPoliceRecords, rememberedCivilian))
    {
        m_lastCivilianCar = kUnusedCarRecord;
    }
    result.racerCar = m_lastCivilianCar;
    result.serviceCar = m_lastPoliceCar;
}

void CFrontendCareer::RestrictFleetCreationToCapacity(
    const PlayerCarDatabaseView& records, FleetUpdatePlan& plan, PoliceFleetIssueResult& result)
{
    if (plan.candidateCount > 0
        && (records.FreeCareerRecordCount() < plan.candidateCount
            || records.FreeCarRecordCount() < plan.requiredCarRecords
            || records.FreeCustomizationRecordCount() < plan.requiredCustomizationRecords))
    {
        result.garageCapacityBlocked = true;
        // Do not issue a partial promotion fleet, but still restore and select
        // any service cars which are already present in the profile.
        plan.candidateCount = 0;
    }
}

void CFrontendCareer::PlanFleetRestoration(
    const PlayerCarDatabaseView& records, FleetUpdatePlan& plan)
{
    for (auto* record : plan.existingCareerRecords)
    {
        if (record && !CarRecordView(record).HasCareerVisibility())
        {
            plan.needsVisibilityRestore = true;
            break;
        }
    }
    for (std::size_t index = 0; index < PlayerCarDatabaseView::Capacity(); ++index)
    {
        auto* record = records.CarRecord(index);
        if (records.IsCarRecordUsed(index) && records.IsCareerVehicleRecord(record)
            && !records.IsCareerVehicleVisible(record) && !ContainsRecord(plan.allPoliceRecords, record))
        {
            plan.needsCivilianRestore = true;
            break;
        }
    }
    plan.keepCurrentService = m_policeBranchActive && plan.currentCarAllowed;
    plan.needsPoliceSelection = !plan.keepCurrentService
        && (plan.rememberedUndercover || plan.hasPreferredPoliceCar || plan.candidateCount > 0);
}

void CFrontendCareer::ApplyFleetUpdatePlan(
    const CareerCarContext& context,
    const PlayerCarDatabaseView& records,
    FleetUpdatePlan& plan,
    PoliceFleetIssueResult& result)
{
    // GarageMain normally captures this baseline later in its startup.  The
    // native method is idempotent while a baseline exists, so taking it now
    // makes the issued cars part of the normal dirty/save path while still
    // letting Car_Select or GarageMain build its list from the updated
    // database.
    context.CaptureCarStable();

    for (auto* record : plan.existingCareerRecords)
    {
        records.SetCareerVehicleVisible(record, true);
    }

    for (std::size_t index = 0; index < plan.candidateCount; ++index)
    {
        const FleetCandidate& candidate = plan.candidates[index];
        const std::uint32_t vehicleBit = VehicleBit(candidate.fleetIndex);
        if (!records.EnsureSourceRecord(candidate.identityA, candidate.identityB, candidate.sourceKey))
        {
            ++result.failed;
            result.failedVehicleMask |= vehicleBit;
            continue;
        }
        auto* careerRecord = records.CreateCareerCar(candidate.sourceKey);
        if (careerRecord)
        {
            plan.allPoliceRecords[candidate.fleetIndex] = careerRecord;
            ++result.issued;
            result.issuedVehicleMask |= vehicleBit;
            if (CarRecordView(careerRecord).CanReadKey()
                && (!plan.hasPreferredPoliceCar || candidate.fleetIndex >= plan.preferredPoliceFleetIndex))
            {
                plan.preferredPoliceCarKey = CarRecordView(careerRecord).GetKey();
                plan.preferredPoliceFleetIndex = candidate.fleetIndex;
                plan.hasPreferredPoliceCar = true;
            }
        }
        else
        {
            ++result.failed;
            result.failedVehicleMask |= vehicleBit;
        }
    }
    // Restore owned civilian/prize cars hidden by earlier versions. They use
    // native ownership and customization records, just like fleet vehicles.
    for (std::size_t index = 0; index < PlayerCarDatabaseView::Capacity(); ++index)
    {
        auto* record = records.CarRecord(index);
        if (!records.IsCarRecordUsed(index) || !records.IsCareerVehicleRecord(record)
            || ContainsRecord(plan.allPoliceRecords, record))
        {
            continue;
        }
        if (records.IsCareerVehicleVisible(record))
        {
            ++result.civilianAlreadyVisible;
            continue;
        }
        records.SetCareerVehicleVisible(record, true);
        ++result.civilianRestored;
    }
}

void CFrontendCareer::SelectServiceVehicle(
    const CareerCarContext& context, FleetUpdatePlan& plan, PoliceFleetIssueResult& result)
{
    // Re-enter the remembered service car (including undercover cars). While
    // already in Police Career, never replace a valid selection on refresh.
    if (!plan.keepCurrentService && plan.rememberedUndercover)
    {
        plan.preferredPoliceCarKey = m_lastPoliceCar;
        plan.hasPreferredPoliceCar = true;
    }
    if (!plan.keepCurrentService && plan.hasPreferredPoliceCar && plan.preferredPoliceCarKey != kUnusedCarRecord)
    {
        context.SelectCurrentCar(plan.preferredPoliceCarKey);
        result.selectedCar = plan.preferredPoliceCarKey;
        result.serviceVehicleSelected = true;
    }
    context.SelectCurrentCar(result.selectedCar);
    if (result.selectedCar != kUnusedCarRecord && (result.serviceVehicleSelected || plan.currentCarAllowed))
    {
        m_lastPoliceCar = result.selectedCar;
    }
    m_policeBranchActive = true;
    result.racerCar = m_lastCivilianCar;
    result.serviceCar = m_lastPoliceCar;
}

std::array<std::uint32_t, kPoliceFleetVehicleCount> CFrontendCareer::PreparePoliceDealerCatalog()
{
    std::array<std::uint32_t, kPoliceFleetVehicleCount> keys{};
    keys.fill(kUnusedCarRecord);
    const auto context = CareerCarContext::Resolve();
    if (!context.userProfile)
    {
        return keys;
    }
    auto* profile = context.userProfile;
    auto* database = nfs::UserProfileView(profile).GetCars().GetNativeObject();
    if (!database)
    {
        return keys;
    }
    const PlayerCarDatabaseView records(database);
    if (!CareerCarContext::CanCaptureCarStable())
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
            context.CaptureCarStable();
        }
        if (records.EnsureSourceRecord(model.identityA, model.identityB, model.sourceKey))
        {
            keys[i] = model.sourceKey;
        }
    }
    return keys;
}

std::size_t CFrontendCareer::PoliceVehicleIndex(std::uint32_t carKey)
{
    constexpr auto missing = static_cast<std::size_t>(-1);
    const auto context = CareerCarContext::Resolve();
    if (!context.userProfile)
    {
        return missing;
    }
    auto* profile = context.userProfile;
    const auto records = nfs::UserProfileView(profile).GetCars();
    if (!records.GetNativeObject())
    {
        return missing;
    }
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
        if (CarRecordView(record).MatchesModel(model.identityA, model.identityB))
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

    const auto context = CareerCarContext::Resolve();
    if (!context.userProfile)
    {
        result.profileUnavailable = true;
        return result;
    }
    auto* userProfile = context.userProfile;

    if (!CareerCarContext::CanCaptureCarStable())
    {
        result.profileUnavailable = true;
        return result;
    }

    auto* playerCarDatabase = nfs::UserProfileView(userProfile).GetCars().GetNativeObject();
    if (!playerCarDatabase)
    {
        result.profileUnavailable = true;
        return result;
    }
    const PlayerCarDatabaseView records(playerCarDatabase);
    const auto profileIdentity = g_pGame->pCareer->PoliceCareerProfile().ActiveIdentity();
    if (m_pScopedUserProfile != userProfile || m_profileIdentity != profileIdentity)
    {
        m_pScopedUserProfile = userProfile;
        m_profileIdentity = profileIdentity;
        m_lastCivilianCar = nPreferredRacerCar;
        m_lastPoliceCar = nPreferredServiceCar;
        m_policeBranchActive = false;
    }
    std::array<native::FECarRecord*, kPoliceFleetVehicleCount> policeRecords{};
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
    std::uint32_t currentCar = kUnusedCarRecord;
    nfs::UserProfileView(userProfile).ReadCurrentCar(currentCar);
    result.previousCar = currentCar;
    result.selectedCar = currentCar;
    auto* const currentRecord = records.FindCarRecordByKey(currentCar);
    const bool currentCarIsPolice = ContainsRecord(policeRecords, currentRecord);
    const bool leavingPoliceBranch = m_policeBranchActive;
    if ((leavingPoliceBranch && records.IsCareerVehicleRecord(currentRecord)) || currentCarIsPolice)
    {
        m_lastPoliceCar = currentCar;
    }
    else if (records.IsCareerVehicleRecord(currentRecord))
    {
        m_lastCivilianCar = currentCar;
    }
    auto* rememberedPolice = records.FindCarRecordByKey(m_lastPoliceCar);
    if (!records.IsCareerVehicleRecord(rememberedPolice))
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
        if (!CarRecordView(record).HasCareerVisibility())
        {
            ++result.alreadyHidden;
            continue;
        }
        requiresMutation = true;
    }
    for (std::size_t index = 0; index < PlayerCarDatabaseView::Capacity(); ++index)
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
    const bool needsCivilianSelection = leavingPoliceBranch || currentCarIsPolice || !records.IsCareerVehicleRecord(
                                            currentRecord
                                        ) || !records.IsCareerVehicleVisible(currentRecord);
    requiresMutation = requiresMutation || needsCivilianSelection;
    if (!requiresMutation)
    {
        context.SelectCurrentCar(result.selectedCar);
        m_policeBranchActive = false;
        result.racerCar = m_lastCivilianCar;
        result.serviceCar = m_lastPoliceCar;
        return result;
    }

    context.CaptureCarStable();
    // Restore all owned racer cars before the ordinary Career package builds
    // its list, including cars hidden by a Police Career session before this
    // ASI instance was started.
    for (std::size_t index = 0; index < PlayerCarDatabaseView::Capacity(); ++index)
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
        if (!record || !CarRecordView(record).HasCareerVisibility())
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
            civilianKey = records.FirstVisibleCareerVehicleKey(policeRecords.data(), policeRecords.size());
        }
        if (civilianKey != kUnusedCarRecord)
        {
            context.SelectCurrentCar(civilianKey);
            m_lastCivilianCar = civilianKey;
            result.selectedCar = civilianKey;
            result.civilianSelected = true;
        }
    }
    context.SelectCurrentCar(result.selectedCar);
    m_policeBranchActive = false;
    result.racerCar = m_lastCivilianCar;
    result.serviceCar = m_lastPoliceCar;
    return result;
}
} // namespace cpa::career
