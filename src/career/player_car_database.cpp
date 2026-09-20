#include "career/fe_career_record.hpp"
#include "vehicle/customization/ride.hpp"
#include "platform/mw05/car_record.hpp"
#include "career/player_car_database.hpp"
#include "frontend/frontend_database.hpp"
#include "vehicle/customization/car_model_attributes.hpp"

#include <array>
#include <cstring>

#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
std::size_t PlayerCarDatabaseView::Capacity()
{
    return game::layout::FEPlayerCarRecordCount;
}

namespace
{
using CarRecord = game::mw05::CarRecord;
using CreateCareerCarFn = void*(CPA_THISCALL*)(void*, std::uint32_t);
using CaptureCarStableFn = void(CPA_THISCALL*)(void*);
constexpr std::uint32_t kUnusedCarRecord = game::car_record::InvalidKey;
// Native prize-car creation at 0x005A427A adds this to the career flags.
// It survives hiding the career bit and must not change record ownership.
} // namespace

std::uint32_t CarRecordView::GetKey() const
{
    return game::Field<std::uint32_t>(m_record, game::layout::FECarRecordKey);
}

bool CarRecordView::CanReadKey() const
{
    return GameMemory::IsReadable(m_record, game::layout::FECarRecordKey + sizeof(std::uint32_t));
}

bool CarRecordView::MatchesModel(
std::uint32_t ecar, std::uint32_t pvehicle) const
{
    return game::Field<std::uint32_t>(m_record, game::layout::FECarRecordIdentityA) == ecar &&
           game::Field<std::uint32_t>(m_record, game::layout::FECarRecordIdentityB) == pvehicle;
}

bool CarRecordView::HasCareerVisibility() const
{
    return (game::Field<std::uint32_t>(m_record, game::layout::FECarRecordFilterBits) & CarRecord::CareerRecordBit) !=
           0;
}

bool CarRecordView::IsCareerVehicle() const
{
    if (!GameMemory::IsReadable(m_record, game::layout::FECarRecordFilterBits + sizeof(std::uint32_t)))
    {
        return false;
    }
    const std::uint32_t filter = game::Field<const std::uint32_t>(m_record, game::layout::FECarRecordFilterBits);
    const std::uint32_t subtype = filter & (CarRecord::RecordSubtypeMask & ~CarRecord::PrizeRecordBit);
    return (filter & CarRecord::RecordCategoryMask) != 0 && (subtype == CarRecord::CareerRecordBit || subtype == 0u);
}
bool CarRecordView::SetCareerVisibility(
bool visible) const
{
    if (!m_writable)
        return false;
    auto& filter = game::Field<std::uint32_t>(m_writable, game::layout::FECarRecordFilterBits);
    if (visible)
        filter |= CarRecord::CareerRecordBit;
    else
        filter &= ~CarRecord::CareerRecordBit;
    return true;
}

PlayerCarDatabaseView::PlayerCarDatabaseView(
native::PlayerCarDatabase* database) :
    database(database)
{
}

bool PlayerCarDatabaseView::CanCreateCareerCar()
{
    const auto create = GameMemory::RebasedFunction<CreateCareerCarFn>(game::address::function::CreateNewCareerCar);
    return GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(create));
}

bool PlayerCarDatabaseView::EnsureSourceRecord(
std::uint32_t identityA, std::uint32_t identityB, std::uint32_t sourceKey) const
{
    if (!CarModelAttributes::IsAvailable())
    {
        return false;
    }
    if (auto* existing = FindCarRecordByKey(sourceKey))
    {
        return CarRecordView(existing).MatchesModel(identityA, identityB);
    }
    using Initialize = void(CPA_THISCALL*)(void*);
    const auto initialize =
    reinterpret_cast<Initialize>(GameMemory::Rebase(game::address::function::InitializeFECarRecord));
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
        game::Field<std::uint32_t>(source.data(), game::layout::FECarRecordKey) = sourceKey;
        game::Field<std::uint32_t>(source.data(), game::layout::FECarRecordIdentityA) = identityA;
        game::Field<std::uint32_t>(source.data(), game::layout::FECarRecordIdentityB) = identityB;
        initialize(source.data());
        std::memcpy(CarRecord(i), source.data(), source.size());
        return true;
    }
    return false;
}

native::FECarRecord* PlayerCarDatabaseView::CreateCareerCar(
std::uint32_t sourceKey) const
{
    const auto create = GameMemory::RebasedFunction<CreateCareerCarFn>(game::address::function::CreateNewCareerCar);
    return static_cast<native::FECarRecord*>(create(database, sourceKey));
}

native::FECarRecord* PlayerCarDatabaseView::CarRecord(
std::size_t index) const
{
    return reinterpret_cast<native::FECarRecord*>(
    reinterpret_cast<std::uint8_t*>(database) + game::layout::FEPlayerCarRecordOffset + index * game::layout::FEPlayerCarRecordStride);
}

bool PlayerCarDatabaseView::IsCarRecordUsed(
std::size_t index) const
{
    return CarRecordView(CarRecord(index)).GetKey() != kUnusedCarRecord;
}

bool PlayerCarDatabaseView::IsCareerVehicleRecord(
const native::FECarRecord* record) const
{
    return CarRecordView(record).IsCareerVehicle();
}

bool PlayerCarDatabaseView::IsCareerVehicleVisible(
const native::FECarRecord* record) const
{
    return CarRecordView(record).IsCareerVehicle() && CarRecordView(record).HasCareerVisibility();
}

native::FECarRecord* PlayerCarDatabaseView::FindCarRecordByKey(
std::uint32_t key) const
{
    if (key == kUnusedCarRecord)
    {
        return nullptr;
    }
    for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
    {
        auto* record = CarRecord(index);
        if (IsCarRecordUsed(index) && CarRecordView(record).GetKey() == key)
        {
            return record;
        }
    }
    return nullptr;
}

bool PlayerCarDatabaseView::HasSource(
std::uint32_t sourceKey) const
{
    for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
    {
        if (IsCarRecordUsed(index) && CarRecordView(CarRecord(index)).GetKey() == sourceKey)
        {
            return true;
        }
    }
    return false;
}

native::FECarRecord* PlayerCarDatabaseView::FindCareerVehicle(
std::uint32_t identityA, std::uint32_t identityB, std::uint32_t sourceKey) const
{
    for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
    {
        auto* record = CarRecord(index);
        if (!IsCarRecordUsed(index))
        {
            continue;
        }
        if (!CarRecordView(record).MatchesModel(identityA, identityB) || CarRecordView(record).GetKey() == sourceKey)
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

void PlayerCarDatabaseView::SetCareerVehicleVisible(
native::FECarRecord* record, bool visible) const
{
    CarRecordView(record).SetCareerVisibility(visible);
}

std::uint32_t PlayerCarDatabaseView::FirstVisibleCareerVehicleKey(
native::FECarRecord* const* excluded, std::size_t excludedCount) const
{
    for (std::size_t index = 0; index < game::layout::FEPlayerCarRecordCount; ++index)
    {
        const auto* record = CarRecord(index);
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

std::size_t PlayerCarDatabaseView::FreeCarRecordCount() const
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

std::size_t PlayerCarDatabaseView::FreeCustomizationRecordCount() const
{
    std::size_t count = 0;
    for (std::size_t index = 0; index < game::layout::FECustomizationRecordCount; ++index)
    {
        const std::size_t offset =
        game::layout::FECustomizationRecordOffset + index * game::layout::FECustomizationRecordStride;
        if (
        FECustomizationRecordView(
        reinterpret_cast<native::FECustomizationRecord*>(reinterpret_cast<std::uint8_t*>(database) + offset))
        .IsFree())
        {
            ++count;
        }
    }
    return count;
}

std::size_t PlayerCarDatabaseView::FreeCareerRecordCount() const
{
    std::size_t count = 0;
    for (std::size_t index = 0; index < game::layout::FECareerRecordCount; ++index)
    {
        const std::size_t offset = game::layout::FECareerRecordOffset + index * game::layout::FECareerRecordStride;
        if (
        FECareerRecordView(
        reinterpret_cast<const native::FECareerRecord*>(reinterpret_cast<const std::uint8_t*>(database) + offset))
        .IsFree())
        {
            ++count;
        }
    }
    return count;
}

CareerCarContext CareerCarContext::Resolve()
{
    auto** slot = reinterpret_cast<native::FrontendDatabase**>(GameMemory::Rebase(game::address::global::FrontendDatabase));
    if (
    !GameMemory::IsReadable(slot) || !GameMemory::IsReadable(*slot, game::layout::FrontendDatabaseMinimumReadableSize))
    {
        return {};
    }
    auto* profile = game::Field<native::UserProfile*>(*slot, game::layout::FrontendDatabaseUserProfile);
    if (!GameMemory::IsReadable(
        profile, game::layout::UserProfilePlayerCarDatabase + game::layout::FEPlayerCarDatabaseSize))
    {
        return {};
    }
    return {*slot, profile};
}

bool CareerCarContext::CanCaptureCarStable()
{
    const auto capture = GameMemory::RebasedFunction<CaptureCarStableFn>(game::address::function::CaptureCarStable);
    return GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(capture));
}

void CareerCarContext::CaptureCarStable() const
{
    const auto capture = GameMemory::RebasedFunction<CaptureCarStableFn>(game::address::function::CaptureCarStable);
    capture(frontendDatabase);
}

bool CareerCarContext::SelectCurrentCar(
std::uint32_t carKey) const
{
    return FrontendDatabaseView::FromNative(frontendDatabase).SelectCurrentCar(UserProfileView(userProfile), carKey);
}
} // namespace cpa::nfs
