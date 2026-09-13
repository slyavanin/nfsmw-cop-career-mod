#include "nfs/player_car_database.hpp"
#include "nfs/car_model_attributes.hpp"

#include <array>
#include <cstring>

#include "core/game_memory.hpp"
#include "core/calling_conventions.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::nfs
{
namespace
{
using CreateCareerCarFn = void*(CPA_THISCALL*)(void*, std::uint32_t);
using CaptureCarStableFn = void(CPA_THISCALL*)(void*);
constexpr std::uint32_t kUnusedCarRecord = game::car_record::InvalidKey;
constexpr std::uint32_t kRecordCategoryMask = 0x000F0000u;
constexpr std::uint32_t kCareerRecordBit = 0x00000002u;
constexpr std::uint32_t kRecordSubtypeMask = 0x0000FFFFu;
} // namespace

std::uint32_t CarRecordView::GetKey() const
{
    return game::Field<std::uint32_t>(m_record, game::layout::FECarRecordKey);
}

bool CarRecordView::CanReadKey() const
{
    return GameMemory::IsReadable(m_record, game::layout::FECarRecordKey + sizeof(std::uint32_t));
}

bool CarRecordView::MatchesModel(std::uint32_t ecar, std::uint32_t pvehicle) const
{
    return game::Field<std::uint32_t>(m_record, game::layout::FECarRecordIdentityA) == ecar &&
           game::Field<std::uint32_t>(m_record, game::layout::FECarRecordIdentityB) == pvehicle;
}

bool CarRecordView::HasCareerVisibility() const
{
    return (game::Field<std::uint32_t>(m_record, game::layout::FECarRecordFilterBits) & kCareerRecordBit) != 0;
}

bool PlayerCarDatabaseView::EnsureSourceRecord(std::uint32_t identityA, std::uint32_t identityB, std::uint32_t sourceKey) const
{
    if (!CarModelAttributes::IsAvailable())
    {
        return false;
    }
    if (auto* existing = FindCarRecordByKey(sourceKey))
    {
        return game::Field<std::uint32_t>(existing, game::layout::FECarRecordIdentityA) == identityA &&
               game::Field<std::uint32_t>(existing, game::layout::FECarRecordIdentityB) == identityB;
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
        game::Field<std::uint32_t>(source.data(), game::layout::FECarRecordKey) = sourceKey;
        game::Field<std::uint32_t>(source.data(), game::layout::FECarRecordIdentityA) = identityA;
        game::Field<std::uint32_t>(source.data(), game::layout::FECarRecordIdentityB) = identityB;
        initialize(source.data());
        std::memcpy(CarRecord(i), source.data(), source.size());
        return true;
    }
    return false;
}

bool PlayerCarDatabaseView::CanCreateCareerCar()
{
    const auto create = GameMemory::RebasedFunction<CreateCareerCarFn>(game::address::function::CreateNewCareerCar);
    return GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(create));
}

std::uint8_t* PlayerCarDatabaseView::CreateCareerCar(std::uint32_t sourceKey) const
{
    const auto create = GameMemory::RebasedFunction<CreateCareerCarFn>(game::address::function::CreateNewCareerCar);
    return static_cast<std::uint8_t*>(create(database, sourceKey));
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

PlayerCarDatabaseView::PlayerCarDatabaseView(std::uint8_t* database) :
    database(database)
{
}

std::uint8_t* PlayerCarDatabaseView::CarRecord(std::size_t index) const
{
    return database + game::layout::FEPlayerCarRecordOffset + index * game::layout::FEPlayerCarRecordStride;
}

bool PlayerCarDatabaseView::IsCarRecordUsed(std::size_t index) const
{
    return game::Field<const std::uint32_t>(CarRecord(index), game::layout::FECarRecordKey) != kUnusedCarRecord;
}

bool PlayerCarDatabaseView::IsCareerVehicleRecord(const std::uint8_t* record) const
{
    if (!GameMemory::IsReadable(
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

bool PlayerCarDatabaseView::IsCareerVehicleVisible(const std::uint8_t* record) const
{
    return IsCareerVehicleRecord(record) && (game::Field<const std::uint32_t>(
                                                 record,
                                                 game::layout::FECarRecordFilterBits
                                             ) & kCareerRecordBit) != 0;
}

std::uint8_t* PlayerCarDatabaseView::FindCarRecordByKey(std::uint32_t key) const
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

bool PlayerCarDatabaseView::HasSource(std::uint32_t sourceKey) const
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

std::uint8_t* PlayerCarDatabaseView::FindCareerVehicle(std::uint32_t identityA, std::uint32_t identityB, std::uint32_t sourceKey) const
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

void PlayerCarDatabaseView::SetCareerVehicleVisible(std::uint8_t* record, bool visible) const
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

std::uint32_t PlayerCarDatabaseView::FirstVisibleCareerVehicleKey(
    std::uint8_t* const* excluded, std::size_t excludedCount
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
            return game::Field<const std::uint32_t>(record, game::layout::FECarRecordKey);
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

std::size_t PlayerCarDatabaseView::FreeCareerRecordCount() const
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

CareerCarContext CareerCarContext::Resolve()
{
    auto** slot = reinterpret_cast<std::uint8_t**>(GameMemory::Rebase(
        game::address::global::FrontendDatabase
    ));
    if (!GameMemory::IsReadable(slot) || !GameMemory::IsReadable(
            *slot,
            game::layout::FrontendDatabaseMinimumReadableSize
        ))
    {
        return {};
    }
    auto* profile = game::Field<std::uint8_t*>(*slot, game::layout::FrontendDatabaseUserProfile);
    if (!GameMemory::IsReadable(
        profile,
        game::layout::UserProfilePlayerCarDatabase + game::layout::FEPlayerCarDatabaseSize
    ))
    {
        return {};
    }
    return {*slot, profile};
}

bool CareerCarContext::SelectCurrentCar(std::uint32_t carKey) const
{
    if (carKey == kUnusedCarRecord || !GameMemory::IsReadable(
            frontendDatabase,
            game::layout::FrontendDatabaseMinimumReadableSize
        ) || !GameMemory::IsReadable(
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
    if (!GameMemory::IsReadable(frontendDatabase, activeCarOffset + sizeof(std::uint32_t)))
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

} // namespace cpa::nfs
