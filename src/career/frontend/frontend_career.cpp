#include "platform/sdk.hpp"
#include "career/frontend/frontend_career.hpp"
#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/Career/PlayerCarDatabase.h>
#include "career/police_career_profile.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/FEngPackage.h>
#include <NFSMODSDK/Game.MW05/Frontend/FrontendDatabase.h>
#include <NFSMODSDK/Game.MW05/Vehicle/CarModelAttributes.h>
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Career/CarRecordAbi.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <vector>

namespace cpa::career
{
using nfs::PlayerCarDatabase;
using nfs::CareerCarContext;
using nfs::CarRecordSnapshot;

namespace
{
constexpr auto invalidKey = mw05::car_record::InvalidKey;
constexpr auto missingSlot = kPoliceFleetVehicleCount;
using KnownModel = CPoliceCareerProfile::SKnownFleetModel;

std::uint32_t GetModelKey(const char* name)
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
    return model.source != invalidKey && model.source >= PlayerCarDatabase::GetCapacity();
}

std::vector<KnownModel> GetConfiguredModels()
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
        if (const auto key = GetModelKey(name))
            models.push_back({key, static_cast<std::uint32_t>(slot)});
    };
    for (std::size_t i = 0; i < kPoliceFleetVehicleCount; ++i)
        add(legacy[i], i);
    // Both shipped presets are always known, even if the user removes their keys.
    const auto defaults = PoliceFleetProgression::GetDefaultConfiguration();
    for (const auto& preset : defaults.presets)
        for (std::size_t i = 0; i < preset.models.size(); ++i)
            add(preset.models[i].c_str(), i);
    for (const auto& preset : PoliceFleetProgression::GetPresets())
        for (std::size_t i = 0; i < preset.models.size(); ++i)
            add(preset.models[i].c_str(), i);
    for (std::size_t i = 0; i < kPoliceFleetVehicleCount; ++i)
        add(PoliceFleetProgression::GetVehicles()[i].modelName, i);
    return models;
}

std::vector<KnownModel> GetKnownModels()
{
    auto models = GetConfiguredModels();
    auto& profile = g_pGame->pCareer->GetPoliceCareerProfile();
    if (profile.HasActivePoliceProfile())
        for (const auto& model : profile.GetState().knownFleetModels)
            if (model.key)
                models.push_back(model);
    return models;
}

std::size_t GetKnownSlot(std::uint32_t key, const std::vector<KnownModel>& models)
{
    for (const auto& model : models)
        if (model.key == key)
            return model.slot;
    return missingSlot;
}

std::size_t GetActiveSlot(std::uint32_t key)
{
    const auto& fleet = PoliceFleetProgression::GetVehicles();
    for (std::size_t i = 0; i < fleet.size(); ++i)
        if (key && GetModelKey(fleet[i].modelName) == key)
            return i;
    return missingSlot;
}

bool IsLoadable(const CarRecordSnapshot& car)
{
    return nfs::CarModelAttributes::CanLoad(car.frontendKey, car.vehicleKey);
}

bool IsServiceAllowed(const CarRecordSnapshot& car, const std::vector<KnownModel>& known)
{
    return (GetKnownSlot(car.vehicleKey, known) == missingSlot || GetActiveSlot(car.vehicleKey) != missingSlot) && IsLoadable(
               car
           );
}

bool RememberModels()
{
    auto& profile = g_pGame->pCareer->GetPoliceCareerProfile();
    return profile.RememberFleetModels(GetConfiguredModels());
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
    auto& profile = g_pGame->pCareer->GetPoliceCareerProfile();
    const auto identity = profile.GetActiveIdentity();
    if (m_pScopedUserProfile != context.userProfile || m_profileIdentity != identity)
    {
        m_pScopedUserProfile = context.userProfile;
        m_profileIdentity = identity;
        m_policeBranchActive = false;
    }
    const auto records = nfs::UserProfile(context.userProfile).GetCars();
    std::vector<CarRecordSnapshot> cars;
    if (!records.EnumerateCars(cars, nfs::CarRecordFilter::Career) || !RememberModels())
    {
        result.profileUnavailable = true;
        return result;
    }
    const auto known = GetKnownModels();
    const auto& fleet = PoliceFleetProgression::GetVehicles();
    ModelIdentity starter;
    if (!ResolveModel(fleet[0].modelName, starter))
    {
        result.unsupportedVehicleMask = 1;
        result.unsupported = 1;
        return result;
    }
    std::uint32_t current = invalidKey;
    nfs::UserProfile(context.userProfile).ReadCurrentCar(current);
    result.previousCar = current;
    result.selectedCar = current;
    std::uint32_t selected = invalidKey;
    for (const auto& car : cars)
    {
        const auto slot = GetActiveSlot(car.vehicleKey);
        if (slot != missingSlot && IsLoadable(car))
            result.existingVehicleMask |= 1u << slot;
        if (!IsServiceAllowed(car, known))
            continue;
        if (selected == invalidKey || car.key == preferredService)
            selected = car.key;
        if (!m_policeBranchActive && car.key == current && GetKnownSlot(car.vehicleKey, known) == missingSlot)
            result.racerCar = current;
    }
    if (m_policeBranchActive)
        for (const auto& car : cars)
            if (car.key == current && IsServiceAllowed(car, known))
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
        if (!PlayerCarDatabase::CanCreateCareerCar() || records.GetFreeCarRecordCount() < needed || !records.
            GetFreeCareerRecordCount() || !records.GetFreeCustomizationRecordCount())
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
        const bool visible = IsServiceAllowed(car, known);
        records.SetCareerVisibility(car.key, visible);
        if (GetKnownSlot(car.vehicleKey, known) == missingSlot && visible)
        {
            if (car.filterBits & mw05::abi::CarRecord::CareerRecordBit)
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
    const auto records = nfs::UserProfile(context.userProfile).GetCars();
    if (!records.IsValid())
        return keys;
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        ModelIdentity model;
        if (!ResolveModel(PoliceFleetProgression::GetVehicles()[i].modelName, model))
            continue;
        context.CaptureCarStable();
        if (records.EnsureSourceRecord(model.frontend, model.vehicle, model.source))
            keys[i] = model.source;
    }
    return keys;
}

std::size_t CFrontendCareer::GetPoliceVehicleIndex(std::uint32_t key)
{
    const auto context = CareerCarContext::Resolve();
    if (!context.userProfile || !nfs::CarModelAttributes::IsAvailable())
        return missingSlot;
    CarRecordSnapshot car;
    if (!nfs::UserProfile(context.userProfile).GetCars().ReadCar(key, car))
        return missingSlot;
    return GetKnownSlot(car.vehicleKey, GetKnownModels());
}

std::size_t CFrontendCareer::GetActivePoliceVehicleIndex(std::uint32_t key)
{
    const auto context = CareerCarContext::Resolve();
    if (!context.userProfile || !PoliceFleetProgression::IsConfigured() || !nfs::CarModelAttributes::IsAvailable())
        return missingSlot;
    CarRecordSnapshot car;
    if (!nfs::UserProfile(context.userProfile).GetCars().ReadCar(key, car) || !IsLoadable(car))
        return missingSlot;
    return GetActiveSlot(car.vehicleKey);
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
    const auto records = nfs::UserProfile(context.userProfile).GetCars();
    std::vector<CarRecordSnapshot> cars;
    if (!records.EnumerateCars(cars, nfs::CarRecordFilter::Career))
    {
        result.profileUnavailable = true;
        return result;
    }
    auto& profile = g_pGame->pCareer->GetPoliceCareerProfile();
    if (profile.HasActivePoliceProfile() && !RememberModels())
    {
        result.profileUnavailable = true;
        return result;
    }
    const auto known = GetKnownModels();
    std::uint32_t current = invalidKey;
    nfs::UserProfile(context.userProfile).ReadCurrentCar(current);
    result.previousCar = current;
    result.selectedCar = current;
    const bool leavingPolice = m_policeBranchActive && m_pScopedUserProfile == context.userProfile && m_profileIdentity
                               == profile.GetActiveIdentity();
    std::uint32_t selected = invalidKey;
    for (const auto& car : cars)
    {
        if (car.key == current && leavingPolice)
            result.serviceCar = current;
        if (GetKnownSlot(car.vehicleKey, known) != missingSlot || !IsLoadable(car))
            continue;
        if (selected == invalidKey || car.key == preferredRacer)
            selected = car.key;
    }
    if (!leavingPolice)
        for (const auto& car : cars)
            if (car.key == current && GetKnownSlot(car.vehicleKey, known) == missingSlot && IsLoadable(car))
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
        const auto slot = GetKnownSlot(car.vehicleKey, known);
        const bool visible = slot == missingSlot && IsLoadable(car);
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
