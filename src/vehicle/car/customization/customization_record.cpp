#include "vehicle/car/customization/customization_record.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/vehicle_customization_functions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::VehicleCustomization;

void FECustomizationRecordView::Initialize() const
{
    vehicle_customization::functions::ConstructCustomization(m_object);
}

bool FECustomizationRecordView::IsFree() const
{
    return GameMemory::IsReadable(m_object, game::layout::FECustomizationRecordAllocation + 1) && game::GetField<
               std::uint8_t>(m_object, game::layout::FECustomizationRecordAllocation) == game::car_record::InvalidIndex;
}

void FECustomizationRecordView::WriteAppearanceParts(CarAppearanceView appearance) const
{
    vehicle_customization::functions::WriteRide(m_object, appearance.GetNativeObject());
}

bool FECustomizationRecordView::ReadInstalledPart(std::size_t slot, std::int16_t& partIndex) const
{
    partIndex = -1;
    if (slot >= Profile::PartSlotCount || !GameMemory::IsReadable(m_object, game::layout::FECustomizationRecordStride))
    {
        return false;
    }
    partIndex = game::GetField<std::int16_t>(m_object, Profile::InstalledParts + slot * sizeof(std::int16_t));
    return true;
}

bool FECustomizationRecordView::TryWriteInstalledParts(CarAppearanceView appearance) const
{
    if (!GameMemory::IsReadable(m_object, game::layout::FECustomizationRecordStride) || IsFree() || !
        GameMemory::IsReadable(appearance.GetNativeObject(), Profile::RideSize) || !GameMemory::MatchesCode(
            Profile::WriteRide,
            Profile::WriteRideSignature
        ))
    {
        return false;
    }
    // Native 56F2F0 writes exactly the 139 int16 part slots; do not reinitialize
    // the record here, as that would release its allocation handle.
    WriteAppearanceParts(appearance);
    return true;
}
} // namespace cpa::nfs
