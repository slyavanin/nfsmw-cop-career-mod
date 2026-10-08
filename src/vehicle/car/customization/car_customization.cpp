#include "vehicle/car/customization/car_customization.hpp"
#include "vehicle/car/pvehicle_attributes.hpp"
#include "vehicle/car/customization/car_appearance.hpp"
#include "vehicle/car/customization/customization_record.hpp"
#include "vehicle/car/car_type_database.hpp"
#include "platform/mw05/vehicle_customization.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
namespace
{
using Profile = game::mw05::VehicleCustomization;
// Installed PE32 SHA256 325304a2cdd5d1d5789c09c90d249774743d1b273889b1093339ac922d56a968.

bool IsSupported()
{
    struct Signature
    {
        std::uintptr_t address;
        const std::uint8_t (&bytes)[16];
    };
    static constexpr Signature signatures[] = {
        {Profile::ConstructPvehicle, Profile::ConstructPvehicleSignature},
        {Profile::DestroyAttribute, Profile::DestroyAttributeSignature},
        {Profile::ModelNameHash, Profile::ModelNameHashSignature},
        {Profile::FindCarType, Profile::FindCarTypeSignature},
        {Profile::InitRide, Profile::InitRideSignature},
        {Profile::RandomParts, Profile::RandomPartsSignature},
        {Profile::RandomPaint, Profile::RandomPaintSignature},
        {Profile::ConstructCustomization, Profile::ConstructCustomizationSignature},
        {Profile::WriteRide, Profile::WriteRideSignature},
    };
    for (const auto& signature : signatures)
    {
        if (!GameMemory::MatchesCode(signature.address, signature.bytes))
        {
            return false;
        }
    }
    return true;
}
} // namespace

bool CarCustomization::IsAvailable()
{
    static const bool available = IsSupported();
    return available;
}

// Same customization pipeline as the race participant factory at 5E8F5E.
CarCustomizationStatus CarCustomization::GenerateRandomAppearance(std::uint32_t key)
{
    Reset();
    if (!IsAvailable())
    {
        return CarCustomizationStatus::Unsupported;
    }
    if (!key)
    {
        return CarCustomizationStatus::InvalidModel;
    }
    int type = Profile::InvalidCarType;
    {
        PVehicleAttributes attributes(key);
        std::uint32_t modelHash = 0;
        if (!attributes.ReadModelNameHash(modelHash) || !CarTypeDatabaseView::Find(modelHash, type))
        {
            return CarCustomizationStatus::InvalidModel;
        }
    } // Release native attribute references before constructing the appearance.
    alignas(4) std::uint8_t storage[Profile::RideSize]{};
    const CarAppearanceView appearance(reinterpret_cast<native::Ride*>(storage));
    appearance.Initialize(type);
    appearance.RandomizeParts();
    appearance.RandomizePaint();
    const FECustomizationRecordView customization(reinterpret_cast<native::FECustomizationRecord*>(m_record.data()));
    customization.Initialize();
    customization.WriteAppearanceParts(appearance);
    m_modelKey = key;
    return CarCustomizationStatus::Ready;
}

void CarCustomization::Reset()
{
    // FE record stores part indices and values; it owns no native allocations.
    m_modelKey = 0;
    m_record.fill(0);
}

native::FECustomizationRecord* CarCustomization::GetNativeObject()
{
    return m_modelKey ? reinterpret_cast<native::FECustomizationRecord*>(m_record.data()) : nullptr;
}
} // namespace cpa::nfs
