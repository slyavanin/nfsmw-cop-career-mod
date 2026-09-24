#include "career/frontend/frontend_career.hpp"
#include "game/game.hpp"
#include "career/player_car_database.hpp"
#include "career/police_career_profile.hpp"
#include "frontend/feng_package.hpp"
#include "frontend/frontend_database.hpp"
#include "vehicle/customization/car_model_attributes.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/car_record.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <vector>

namespace cpa::career
{
using nfs::PlayerCarDatabaseView;
using nfs::CareerCarContext;
using nfs::CarRecordSnapshot;

namespace
{
constexpr auto invalidKey = game::car_record::InvalidKey;
constexpr auto missingSlot = kPoliceFleetVehicleCount;
using KnownModel = CPoliceCareerProfile::SKnownFleetModel;

std::uint32_t ModelKey(const char* name)
{
    if (!name || !*name)
        return 0;
    char lower[64]{};
    if (std::strlen(name) >= sizeof(lower))
        return 0;
    for (std::size_t i = 0; name[i]; ++i)
        lower[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(name[i])));
    return nfs::CarModelAttributes::HashName(lower);
}

struct ModelIdentity
{
    std::uint32_t frontend = 0;
    std::uint32_t vehicle = 0;
    std::uint32_t source = invalidKey;
};

bool ResolveModel(const char* name, ModelIdentity& model)
{
    if (!name || !*name || !nfs::CarModelAttributes::IsAvailable())
        return false;
    char lower[64]{};
    if (std::strlen(name) >= sizeof(lower))
        return false;
    for (std::size_t i = 0; name[i]; ++i)
        lower[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(name[i])));
    if (!nfs::CarModelAttributes::Resolve(lower, model.frontend, model.vehicle) || !nfs::CarModelAttributes::CanLoad(
            model.frontend,
            model.vehicle
        ))
        return false;
    char source[80]{};
    std::snprintf(source, sizeof(source), "cpa_model_%s", lower);
    model.source = nfs::CarModelAttributes::HashName(source);
    return model.source != invalidKey && model.source >= PlayerCarDatabaseView::Capacity();
}

std::vector<KnownModel> ConfiguredModels()
{
    // Historical IDs remain police even if their INI entries have been removed.
    constexpr const char* legacy[] = {
        "copmidsize",
        "copgto",
        "copsport",
        "copsporthench",
        "copmidsizeint",
        "copghost",
        "copsuvl",
        "copsuv",
        "copgtoghost",
        "copsportghost"
    };
    std::vector<KnownModel> models;
    const auto add = [&](const char* name, std::size_t slot)
    {
        if (const auto key = ModelKey(name))
            models.push_back({key, static_cast<std::uint32_t>(slot)});
    };
    for (std::size_t i = 0; i < kPoliceFleetVehicleCount; ++i)
        add(legacy[i], i);
    // Both shipped presets are always known, even if the user removes their keys.
    const auto defaults = PoliceFleetProgression::DefaultConfiguration();
    for (const auto& preset : defaults.presets)
        for (std::size_t i = 0; i < preset.models.size(); ++i)
            add(preset.models[i].c_str(), i);
    for (const auto& preset : PoliceFleetProgression::Presets())
        for (std::size_t i = 0; i < preset.models.size(); ++i)
            add(preset.models[i].c_str(), i);
    for (std::size_t i = 0; i < kPoliceFleetVehicleCount; ++i)
        add(PoliceFleetProgression::Vehicles()[i].modelName, i);
    return models;
}

std::vector<KnownModel> KnownModels()
{
    auto models = ConfiguredModels();
    auto& profile = g_pGame->pCareer->PoliceCareerProfile();
    if (profile.HasActivePoliceProfile())
        for (const auto& model : profile.State().knownFleetModels)
            if (model.key)
                models.push_back(model);
    return models;
}

std::size_t KnownSlot(std::uint32_t key, const std::vector<KnownModel>& models)
{
    for (const auto& model : models)
        if (model.key == key)
            return model.slot;
    return missingSlot;
}

std::size_t ActiveSlot(std::uint32_t key)
{
    const auto& fleet = PoliceFleetProgression::Vehicles();
    for (std::size_t i = 0; i < fleet.size(); ++i)
        if (key && ModelKey(fleet[i].modelName) == key)
            return i;
    return missingSlot;
}

bool Loadable(const CarRecordSnapshot& car)
{
    return nfs::CarModelAttributes::CanLoad(car.frontendKey, car.vehicleKey);
}

bool ServiceAllowed(const CarRecordSnapshot& car, const std::vector<KnownModel>& known)
{
    return (KnownSlot(car.vehicleKey, known) == missingSlot || ActiveSlot(car.vehicleKey) != missingSlot) && Loadable(
               car
           );
}

bool RememberModels()
{
    auto& profile = g_pGame->pCareer->PoliceCareerProfile();
    return profile.RememberFleetModels(ConfiguredModels());
}
} // namespace

bool CFrontendCareer::IsCareerCarListPackage(const void* package)
{
    return nfs::CFEngPackage("GarageMain.fng").MatchesNativePackage(package) || nfs::CFEngPackage("Car_Select.fng").
           MatchesNativePackage(package);
}

PoliceFleetIssueResult CFrontendCareer::IssueUnlockedPoliceFleet(
    std::uint8_t bin,
    std::uint32_t preferredService,
    std::uint32_t preferredRacer,
    std::size_t purchaseIndex
)
{
    PoliceFleetIssueResult result{};
    result.currentBin = bin;
    result.racerCar = preferredRacer;
    result.serviceCar = preferredService;
    const auto context = CareerCarContext::Resolve();
    if (!context.userProfile || !PoliceFleetProgression::IsConfigured() || !
        PoliceFleetProgression::IsValidCareerBin(bin) || !nfs::CarModelAttributes::IsAvailable() || !
        CareerCarContext::CanCaptureCarStable())
    {
        result.profileUnavailable = true;
        return result;
    }
    auto& profile = g_pGame->pCareer->PoliceCareerProfile();
    const auto identity = profile.ActiveIdentity();
    if (m_pScopedUserProfile != context.userProfile || m_profileIdentity != identity)
    {
        m_pScopedUserProfile = context.userProfile;
        m_profileIdentity = identity;
        m_policeBranchActive = false;
    }
    const auto records = nfs::UserProfileView(context.userProfile).GetCars();
    std::vector<CarRecordSnapshot> cars;
    if (!records.EnumerateCars(cars, nfs::CarRecordFilter::Career) || !RememberModels())
    {
        result.profileUnavailable = true;
        return result;
    }
    const auto known = KnownModels();
    const auto& fleet = PoliceFleetProgression::Vehicles();
    ModelIdentity starter;
    if (!ResolveModel(fleet[0].modelName, starter))
    {
        result.unsupportedVehicleMask = 1;
        result.unsupported = 1;
        return result;
    }
    std::uint32_t current = invalidKey;
    nfs::UserProfileView(context.userProfile).ReadCurrentCar(current);
    result.previousCar = current;
    result.selectedCar = current;
    std::uint32_t selected = invalidKey;
    for (const auto& car : cars)
    {
        const auto slot = ActiveSlot(car.vehicleKey);
        if (slot != missingSlot && Loadable(car))
            result.existingVehicleMask |= 1u << slot;
        if (!ServiceAllowed(car, known))
            continue;
        if (selected == invalidKey || car.key == preferredService)
            selected = car.key;
        if (!m_policeBranchActive && car.key == current && KnownSlot(car.vehicleKey, known) == missingSlot)
            result.racerCar = current;
    }
    if (m_policeBranchActive)
        for (const auto& car : cars)
            if (car.key == current && ServiceAllowed(car, known))
                selected = current;
    for (std::size_t i = 0; i < fleet.size(); ++i)
    {
        if (PoliceFleetProgression::IsUnlocked(bin, fleet[i]))
            ++result.unlocked;
        if (result.existingVehicleMask & (1u << i))
            ++result.alreadyIssued;
    }
    // Explicit acquisitions and empty-garage recovery are separate from rank unlocks.
    std::size_t createSlot = missingSlot;
    if (purchaseIndex < fleet.size())
    {
        if (!PoliceFleetProgression::IsUnlocked(bin, fleet[purchaseIndex]))
            return result;
        if (!(result.existingVehicleMask & (1u << purchaseIndex)))
            createSlot = purchaseIndex;
    }
    else
        if (selected == invalidKey)
            createSlot = 0;
    if (createSlot != missingSlot)
    {
        ModelIdentity model;
        if (!ResolveModel(fleet[createSlot].modelName, model))
        {
            result.unsupported = 1;
            result.unsupportedVehicleMask = 1u << createSlot;
            return result;
        }
        // A saved instance with broken references must not be replaced by a
        // duplicate. Keep its ownership and require the missing assets instead.
        for (const auto& car : cars)
        {
            if (car.vehicleKey == model.vehicle)
            {
                result.unsupported = 1;
                result.unsupportedVehicleMask = 1u << createSlot;
                return result;
            }
        }
        const auto needed = records.HasSource(model.source) ? 1u : 2u;
        if (!PlayerCarDatabaseView::CanCreateCareerCar() || records.FreeCarRecordCount() < needed || !records.
            FreeCareerRecordCount() || !records.FreeCustomizationRecordCount())
        {
            result.garageCapacityBlocked = true;
            return result;
        }
        context.CaptureCarStable();
        if (!records.EnsureSourceRecord(model.frontend, model.vehicle, model.source))
        {
            result.failed = 1;
            result.failedVehicleMask = 1u << createSlot;
            return result;
        }
        const auto created = records.TryCreateCareerCar(model.source);
        if (created.status != nfs::CareerCarCreateStatus::Created)
        {
            result.failed = 1;
            result.failedVehicleMask = 1u << createSlot;
            return result;
        }
        cars.push_back(created.car);
        selected = created.car.key;
        result.issued = 1;
        result.issuedVehicleMask = 1u << createSlot;
    }
    if (selected == invalidKey)
        return result;
    context.CaptureCarStable();
    // The selection primitive does not depend on list visibility. Do not hide the
    // previous selection until a usable replacement was successfully selected.
    if (!context.SelectCurrentCar(selected))
        return result;
    for (const auto& car : cars)
    {
        const bool visible = ServiceAllowed(car, known);
        records.SetCareerVisibility(car.key, visible);
        if (KnownSlot(car.vehicleKey, known) == missingSlot && visible)
        {
            if (car.filterBits & game::mw05::CarRecord::CareerRecordBit)
                ++result.civilianAlreadyVisible;
            else
                ++result.civilianRestored;
        }
    }
    result.selectedCar = selected;
    result.serviceCar = selected;
    result.serviceVehicleSelected = selected != current;
    result.garageReady = true;
    m_policeBranchActive = true;
    return result;
}

std::array<std::uint32_t, kPoliceFleetVehicleCount> CFrontendCareer::PreparePoliceDealerCatalog()
{
    std::array<std::uint32_t, kPoliceFleetVehicleCount> keys{};
    keys.fill(invalidKey);
    const auto context = CareerCarContext::Resolve();
    if (!context.userProfile || !PoliceFleetProgression::IsConfigured() || !nfs::CarModelAttributes::IsAvailable() || !
        CareerCarContext::CanCaptureCarStable() || !RememberModels())
        return keys;
    const auto records = nfs::UserProfileView(context.userProfile).GetCars();
    if (!records.IsValid())
        return keys;
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        ModelIdentity model;
        if (!ResolveModel(PoliceFleetProgression::Vehicles()[i].modelName, model))
            continue;
        context.CaptureCarStable();
        if (records.EnsureSourceRecord(model.frontend, model.vehicle, model.source))
            keys[i] = model.source;
    }
    return keys;
}

std::size_t CFrontendCareer::PoliceVehicleIndex(std::uint32_t key)
{
    const auto context = CareerCarContext::Resolve();
    if (!context.userProfile || !nfs::CarModelAttributes::IsAvailable())
        return missingSlot;
    CarRecordSnapshot car;
    if (!nfs::UserProfileView(context.userProfile).GetCars().ReadCar(key, car))
        return missingSlot;
    return KnownSlot(car.vehicleKey, KnownModels());
}

std::size_t CFrontendCareer::ActivePoliceVehicleIndex(std::uint32_t key)
{
    const auto context = CareerCarContext::Resolve();
    if (!context.userProfile || !PoliceFleetProgression::IsConfigured() || !nfs::CarModelAttributes::IsAvailable())
        return missingSlot;
    CarRecordSnapshot car;
    if (!nfs::UserProfileView(context.userProfile).GetCars().ReadCar(key, car) || !Loadable(car))
        return missingSlot;
    return ActiveSlot(car.vehicleKey);
}

PoliceFleetHideResult CFrontendCareer::HidePoliceFleetFromCareer(
    std::uint32_t preferredRacer,
    std::uint32_t preferredService
)
{
    PoliceFleetHideResult result{};
    result.racerCar = preferredRacer;
    result.serviceCar = preferredService;
    const auto context = CareerCarContext::Resolve();
    if (!context.userProfile || !nfs::CarModelAttributes::IsAvailable() || !CareerCarContext::CanCaptureCarStable())
    {
        result.profileUnavailable = true;
        return result;
    }
    const auto records = nfs::UserProfileView(context.userProfile).GetCars();
    std::vector<CarRecordSnapshot> cars;
    if (!records.EnumerateCars(cars, nfs::CarRecordFilter::Career))
    {
        result.profileUnavailable = true;
        return result;
    }
    auto& profile = g_pGame->pCareer->PoliceCareerProfile();
    if (profile.HasActivePoliceProfile() && !RememberModels())
    {
        result.profileUnavailable = true;
        return result;
    }
    const auto known = KnownModels();
    std::uint32_t current = invalidKey;
    nfs::UserProfileView(context.userProfile).ReadCurrentCar(current);
    result.previousCar = current;
    result.selectedCar = current;
    const bool leavingPolice = m_policeBranchActive && m_pScopedUserProfile == context.userProfile && m_profileIdentity
                               == profile.ActiveIdentity();
    std::uint32_t selected = invalidKey;
    for (const auto& car : cars)
    {
        if (car.key == current && leavingPolice)
            result.serviceCar = current;
        if (KnownSlot(car.vehicleKey, known) != missingSlot || !Loadable(car))
            continue;
        if (selected == invalidKey || car.key == preferredRacer)
            selected = car.key;
    }
    if (!leavingPolice)
        for (const auto& car : cars)
            if (car.key == current && KnownSlot(car.vehicleKey, known) == missingSlot && Loadable(car))
                selected = current;
    if (selected == invalidKey)
    {
        result.profileUnavailable = true;
        return result;
    }
    context.CaptureCarStable();
    if (!context.SelectCurrentCar(selected))
    {
        result.profileUnavailable = true;
        return result;
    }
    for (const auto& car : cars)
    {
        const auto slot = KnownSlot(car.vehicleKey, known);
        const bool visible = slot == missingSlot && Loadable(car);
        records.SetCareerVisibility(car.key, visible);
        if (slot != missingSlot)
        {
            ++result.hidden;
            result.hiddenVehicleMask |= 1u << slot;
        }
        else
            if (visible)
                ++result.civilianRestored;
    }
    result.selectedCar = selected;
    result.racerCar = selected;
    result.civilianSelected = true;
    m_policeBranchActive = false;
    return result;
}
} // namespace cpa::career
