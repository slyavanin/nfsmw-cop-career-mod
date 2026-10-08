#include "career/fe_career_record.hpp"
#include "vehicle/car/customization/car_appearance.hpp"
#include "vehicle/car/customization/customization_record.hpp"
#include "platform/mw05/car_record.hpp"
#include "career/player_car_database.hpp"
#include "ui/frontend/frontend_database.hpp"
#include "vehicle/car/car_model_attributes.hpp"
#include "vehicle/car/customization/car_customization.hpp"
#include "vehicle/car/pvehicle_attributes.hpp"
#include "vehicle/car/car_type_database.hpp"

#include <array>
#include <cstring>

#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
std::size_t PlayerCarDatabaseView::GetCapacity()
{
    return game::layout::FEPlayerCarRecordCount;
}

namespace
{
using CarRecordLayout = game::mw05::CarRecord;
using CreateCareerCarFn = void*(CPA_THISCALL*)(void*, std::uint32_t);
using CaptureCarStableFn = void(CPA_THISCALL*)(void*);
constexpr std::uint32_t kUnusedCarRecord = game::car_record::InvalidKey;
// Native prize-car creation at 0x005A427A adds this to the career flags.
// It survives hiding the career bit and must not change record ownership.
} // namespace

std::uint32_t CarRecordView::GetKey() const
{
    return game::GetField<std::uint32_t>(m_record, game::layout::FECarRecordKey);
}

bool CarRecordView::CanReadKey() const
{
    return GameMemory::IsReadable(m_record, game::layout::FECarRecordKey + sizeof(std::uint32_t));
}

bool CarRecordView::MatchesModel(std::uint32_t ecar, std::uint32_t pvehicle) const
{
    return game::GetField<std::uint32_t>(m_record, game::layout::FECarRecordIdentityA) == ecar && game::GetField<
               std::uint32_t>(m_record, game::layout::FECarRecordIdentityB) == pvehicle;
}

bool CarRecordView::HasCareerVisibility() const
{
    return (game::GetField<std::uint32_t>(m_record, game::layout::FECarRecordFilterBits) &
            CarRecordLayout::CareerRecordBit) != 0;
}

bool CarRecordView::IsCareerVehicle() const
{
    if (!GameMemory::IsReadable(m_record, game::layout::FECarRecordFilterBits + sizeof(std::uint32_t)))
    {
        return false;
    }
    const std::uint32_t filter = game::GetField<const std::uint32_t>(m_record, game::layout::FECarRecordFilterBits);
    const std::uint32_t subtype = filter & (CarRecordLayout::RecordSubtypeMask & ~CarRecordLayout::PrizeRecordBit);
    return (filter & CarRecordLayout::RecordCategoryMask) != 0 && (
               subtype == CarRecordLayout::CareerRecordBit || subtype == 0u);
}

bool CarRecordView::SetCareerVisibility(bool visible) const
{
    if (!m_writable)
    {
        return false;
    }
    auto& filter = game::GetField<std::uint32_t>(m_writable, game::layout::FECarRecordFilterBits);
    if (visible)
    {
        filter |= CarRecordLayout::CareerRecordBit;
    }
    else
    {
        filter &= ~CarRecordLayout::CareerRecordBit;
    }
    return true;
}

PlayerCarDatabaseView::PlayerCarDatabaseView(native::PlayerCarDatabase* database) :
    database(database)
{
}

bool PlayerCarDatabaseView::CanCreateCareerCar()
{
    return GameMemory::MatchesCode(
        game::address::function::CreateNewCareerCar,
        CarRecordLayout::CreateCareerCarSignature
    );
}

bool PlayerCarDatabaseView::IsValid() const
{
    return GameMemory::IsReadable(database, game::layout::FEPlayerCarDatabaseSize);
}

bool PlayerCarDatabaseView::ReadCar(std::uint32_t key, CarRecordSnapshot& car) const
{
    car = {};
    if (!IsValid())
    {
        return false;
    }
    const auto* record = FindCarRecordByKey(key);
    if (!record)
    {
        return false;
    }
    car.key = key;
    car.frontendKey = game::GetField<std::uint32_t>(record, game::layout::FECarRecordIdentityA);
    car.vehicleKey = game::GetField<std::uint32_t>(record, game::layout::FECarRecordIdentityB);
    car.filterBits = game::GetField<std::uint32_t>(record, game::layout::FECarRecordFilterBits);
    car.customizationHandle = game::GetField<std::uint8_t>(record, CarRecordLayout::CustomizationHandle);
    car.careerHandle = game::GetField<std::uint8_t>(record, CarRecordLayout::CareerHandle);
    return true;
}

bool PlayerCarDatabaseView::EnumerateCars(std::vector<CarRecordSnapshot>& cars, CarRecordFilter filter) const
{
    cars.clear();
    if (!IsValid())
    {
        return false;
    }
    for (std::size_t i = 0; i < GetCapacity(); ++i)
    {
        const auto* record = GetCarRecord(i);
        if (!IsCarRecordUsed(i) || (filter != CarRecordFilter::All && !IsCareerVehicleRecord(record)) || (
                filter == CarRecordFilter::VisibleCareer && !IsCareerVehicleVisible(record)))
        {
            continue;
        }
        CarRecordSnapshot car;
        if (ReadCar(CarRecordView(record).GetKey(), car))
        {
            cars.push_back(car);
        }
    }
    return true;
}

CareerCarCreateResult PlayerCarDatabaseView::TryCreateCareerCar(std::uint32_t sourceKey) const
{
    CareerCarCreateResult result;
    if (!IsValid())
    {
        return result;
    }
    if (!CanCreateCareerCar() || !CarModelAttributes::IsAvailable())
    {
        result.status = CareerCarCreateStatus::Unsupported;
        return result;
    }
    CarRecordSnapshot source;
    if (!ReadCar(sourceKey, source) || !source.frontendKey || !source.vehicleKey)
    {
        result.status = CareerCarCreateStatus::InvalidSource;
        return result;
    }
    // Validate the source's loaded model and its frontend identity before the
    // native constructor starts allocating any profile slots.
    {
        PVehicleAttributes attributes(source.vehicleKey);
        const auto* reference = attributes.GetInstance().Get(game::car_model_attribute::FrontendReference, 0);
        if (!GameMemory::IsReadable(reference, 12) || reference[1] != source.frontendKey || !
            AttributeCollectionView::Find(reference[0], reference[1]).IsValid())
        {
            result.status = CareerCarCreateStatus::InvalidSource;
            return result;
        }
    }
    if (!GetFreeCarRecordCount())
    {
        result.status = CareerCarCreateStatus::NoCarSlots;
    }
    else if (!GetFreeCustomizationRecordCount())
    {
        result.status = CareerCarCreateStatus::NoCustomizationSlots;
    }
    else if (!GetFreeCareerRecordCount())
    {
        result.status = CareerCarCreateStatus::NoCareerSlots;
    }
    else
    {
        auto* record = CreateCareerCar(sourceKey);
        // Resolve again by key; no borrowed native pointer escapes this operation.
        if (GameMemory::IsReadable(record, game::layout::FEPlayerCarRecordStride) && ReadCar(
                CarRecordView(record).GetKey(),
                result.car
            ))
        {
            result.status = CareerCarCreateStatus::Created;
        }
        else
        {
            result.status = CareerCarCreateStatus::NativeFailure;
        }
    }
    return result;
}

bool PlayerCarDatabaseView::SetCareerVisibility(std::uint32_t key, bool visible) const
{
    if (!IsValid())
    {
        return false;
    }
    auto* record = FindCarRecordByKey(key);
    return record && IsCareerVehicleRecord(record) && CarRecordView(record).SetCareerVisibility(visible);
}

bool PlayerCarDatabaseView::ReadInstalledPart(std::uint32_t key, std::size_t slot, std::int16_t& partIndex) const
{
    return FECustomizationRecordView(FindCustomization(key)).ReadInstalledPart(slot, partIndex);
}

bool PlayerCarDatabaseView::ApplyAppearanceParts(std::uint32_t key, const CarAppearanceView& appearance) const
{
    auto* record = FindCustomization(key);
    CarRecordSnapshot car;
    int appearanceType = 0;
    if (!record || !CarCustomization::IsAvailable() || !ReadCar(key, car) || !appearance.ReadCarType(appearanceType))
    {
        return false;
    }
    {
        PVehicleAttributes attributes(car.vehicleKey);
        std::uint32_t modelHash = 0;
        int carType = 0;
        if (!attributes.ReadModelNameHash(modelHash) || !CarTypeDatabaseView::Find(modelHash, carType) || carType !=
            appearanceType)
        {
            return false;
        }
    }
    return FECustomizationRecordView(record).TryWriteInstalledParts(appearance);
}

bool PlayerCarDatabaseView::EnsureSourceRecord(
    std::uint32_t identityA,
    std::uint32_t identityB,
    std::uint32_t sourceKey
) const
{
    if (!CarModelAttributes::IsAvailable())
    {
        return false;
    }
    if (auto* existing = FindCarRecordByKey(sourceKey))
    {
        if (CarRecordView(existing).MatchesModel(identityA, identityB))
            return true;
        // Only refresh an unowned synthetic catalog source. Never rewrite an
        // owned car when an asset changes its frontend reference.
        CarRecordSnapshot source;
        if (IsCareerVehicleRecord(existing) || !ReadCar(sourceKey, source) || source.customizationHandle != 0xFF ||
            source.careerHandle != 0xFF || source.vehicleKey != identityB)
            return false;
        game::GetField<std::uint32_t>(existing, game::layout::FECarRecordIdentityA) = identityA;
        return true;
    }
    using Initialize = void(CPA_THISCALL*)(void*);
    const auto initialize = reinterpret_cast<Initialize>(GameMemory::Rebase(
        game::address::function::InitializeFECarRecord
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<void*>(initialize)))
    {
        return false;
    }
    for (std::size_t i = 0; i < game::layout::FEPlayerCarRecordCount; ++i)
    {
        if (IsCarRecordUsed(i))
        {
            continue;
        }
        // Native stock initialization has no customization or career ownership.
        // Publish only after initializing a complete record on the stack.
        alignas(4) std::array<std::uint8_t, 0x14> source{};
        game::GetField<std::uint32_t>(source.data(), game::layout::FECarRecordKey) = sourceKey;
        game::GetField<std::uint32_t>(source.data(), game::layout::FECarRecordIdentityA) = identityA;
        game::GetField<std::uint32_t>(source.data(), game::layout::FECarRecordIdentityB) = identityB;
        initialize(source.data());
        std::memcpy(GetCarRecord(i), source.data(), source.size());
        return true;
    }
    return false;
}

native::FECarRecord* PlayerCarDatabaseView::CreateCareerCar(std::uint32_t sourceKey) const
{
    const auto create = GameMemory::GetRebasedFunction<CreateCareerCarFn>(game::address::function::CreateNewCareerCar);
    return static_cast<native::FECarRecord*>(create(database, sourceKey));
}

native::FECarRecord* PlayerCarDatabaseView::GetCarRecord(std::size_t index) const
{
    if (!database || index >= GetCapacity())
    {
        return nullptr;
    }
    return reinterpret_cast<native::FECarRecord*>(
        reinterpret_cast<std::uint8_t*>(database) + game::layout::FEPlayerCarRecordOffset + index *
        game::layout::FEPlayerCarRecordStride);
}

bool PlayerCarDatabaseView::IsCarRecordUsed(std::size_t index) const
{
    const CarRecordView record(GetCarRecord(index));
    return record.CanReadKey() && record.GetKey() != kUnusedCarRecord;
}

bool PlayerCarDatabaseView::IsCareerVehicleRecord(const native::FECarRecord* record) const
{
    return CarRecordView(record).IsCareerVehicle();
}

bool PlayerCarDatabaseView::IsCareerVehicleVisible(const native::FECarRecord* record) const
{
    const auto car = CarRecordView(record);
    return car.IsCareerVehicle() && car.HasCareerVisibility();
}

native::FECarRecord* PlayerCarDatabaseView::FindCarRecordByKey(std::uint32_t key) const
{
    if (key == kUnusedCarRecord)
    {
        return nullptr;
    }
    for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
    {
        auto* record = GetCarRecord(index);
        if (IsCarRecordUsed(index) && CarRecordView(record).GetKey() == key)
        {
            return record;
        }
    }
    return nullptr;
}

bool PlayerCarDatabaseView::HasSource(std::uint32_t sourceKey) const
{
    for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
    {
        if (IsCarRecordUsed(index) && CarRecordView(GetCarRecord(index)).GetKey() == sourceKey)
        {
            return true;
        }
    }
    return false;
}

native::FECarRecord* PlayerCarDatabaseView::FindCareerVehicle(
    std::uint32_t identityA,
    std::uint32_t identityB,
    std::uint32_t sourceKey
) const
{
    for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
    {
        auto* record = GetCarRecord(index);
        if (!IsCarRecordUsed(index))
        {
            continue;
        }
        const auto car = CarRecordView(record);
        if (!car.MatchesModel(identityA, identityB) || car.GetKey() == sourceKey)
        {
            continue;
        }
        if (IsCareerVehicleRecord(record))
        {
            return record;
        }
    }
    return nullptr;
}

void PlayerCarDatabaseView::SetCareerVehicleVisible(native::FECarRecord* record, bool visible) const
{
    CarRecordView(record).SetCareerVisibility(visible);
}

std::uint32_t PlayerCarDatabaseView::GetFirstVisibleCareerVehicleKey(
    native::FECarRecord* const* excluded,
    std::size_t excludedCount
) const
{
    for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
    {
        const auto* record = GetCarRecord(index);
        if (!IsCarRecordUsed(index))
        {
            continue;
        }
        bool isExcluded = false;
        for (std::size_t excludedIndex = 0; excludedIndex < excludedCount; ++excludedIndex)
        {
            if (record == excluded[excludedIndex])
            {
                isExcluded = true;
                break;
            }
        }
        if (!isExcluded && IsCareerVehicleVisible(record))
        {
            return CarRecordView(record).GetKey();
        }
    }
    return kUnusedCarRecord;
}

std::size_t PlayerCarDatabaseView::GetFreeCarRecordCount() const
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

std::size_t PlayerCarDatabaseView::GetFreeCustomizationRecordCount() const
{
    std::size_t count = 0;
    for (std::size_t index = 0; index < game::layout::FECustomizationRecordCount; ++index)
    {
        const std::size_t offset = game::layout::FECustomizationRecordOffset + index *
                                   game::layout::FECustomizationRecordStride;
        if (FECustomizationRecordView(
            reinterpret_cast<native::FECustomizationRecord*>(reinterpret_cast<std::uint8_t*>(database) + offset)
        ).IsFree())
        {
            ++count;
        }
    }
    return count;
}

std::size_t PlayerCarDatabaseView::GetFreeCareerRecordCount() const
{
    std::size_t count = 0;
    for (std::size_t index = 0; index < game::layout::FECareerRecordCount; ++index)
    {
        const std::size_t offset = game::layout::FECareerRecordOffset + index * game::layout::FECareerRecordStride;
        if (FECareerRecordView(
            reinterpret_cast<const native::FECareerRecord*>(reinterpret_cast<const std::uint8_t*>(database) + offset)
        ).IsFree())
        {
            ++count;
        }
    }
    return count;
}

native::FECustomizationRecord* PlayerCarDatabaseView::FindCustomization(std::uint32_t key) const
{
    CarRecordSnapshot car;
    if (!ReadCar(key, car) || car.customizationHandle >= game::layout::FECustomizationRecordCount)
    {
        return nullptr;
    }
    auto* record = reinterpret_cast<native::FECustomizationRecord*>(
        reinterpret_cast<std::uint8_t*>(database) + game::layout::FECustomizationRecordOffset + car.customizationHandle
        * game::layout::FECustomizationRecordStride);
    return game::GetField<std::uint8_t>(record, game::layout::FECustomizationRecordAllocation) == car.customizationHandle
               ? record
               : nullptr;
}

CareerCarContext CareerCarContext::Resolve()
{
    auto** slot = reinterpret_cast<native::FrontendDatabase**>(GameMemory::Rebase(
        game::address::global::FrontendDatabase
    ));
    if (!GameMemory::IsReadable(slot) || !GameMemory::IsReadable(
            *slot,
            game::layout::FrontendDatabaseMinimumReadableSize
        ))
    {
        return {};
    }
    auto* profile = game::GetField<native::UserProfile*>(*slot, game::layout::FrontendDatabaseUserProfile);
    if (!GameMemory::IsReadable(
        profile,
        game::layout::UserProfilePlayerCarDatabase + game::layout::FEPlayerCarDatabaseSize
    ))
    {
        return {};
    }
    return {*slot, profile};
}

bool CareerCarContext::CanCaptureCarStable()
{
    const auto capture = GameMemory::GetRebasedFunction<CaptureCarStableFn>(game::address::function::CaptureCarStable);
    return GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(capture));
}

void CareerCarContext::CaptureCarStable() const
{
    const auto capture = GameMemory::GetRebasedFunction<CaptureCarStableFn>(game::address::function::CaptureCarStable);
    capture(frontendDatabase);
}

bool CareerCarContext::SelectCurrentCar(std::uint32_t carKey) const
{
    const auto profile = UserProfileView(userProfile);
    CarRecordSnapshot car;
    if (!profile.GetCars().ReadCar(carKey, car))
    {
        return false;
    }
    return FrontendDatabaseView::CreateFromNative(frontendDatabase).SelectCurrentCar(profile, carKey);
}
} // namespace cpa::nfs
