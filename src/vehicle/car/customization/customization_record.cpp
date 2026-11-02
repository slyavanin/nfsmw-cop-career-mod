#include "vehicle/car/customization/customization_record.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Abi/VehicleCustomizationFunctions.h>
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
using Profile = mw05::abi::VehicleCustomization;

void FECustomizationRecordView::Initialize() const
{
    mw05::abi::vehicle_customization::functions::ConstructCustomization(m_object);
}

bool FECustomizationRecordView::IsFree() const
{
    return GameMemory::IsReadable(m_object, mw05::layout::FECustomizationRecordAllocation + 1) && mw05::GetField<
               std::uint8_t>(m_object, mw05::layout::FECustomizationRecordAllocation) == mw05::car_record::InvalidIndex;
}

void FECustomizationRecordView::WriteAppearanceParts(CarAppearanceView appearance) const
{
    mw05::abi::vehicle_customization::functions::WriteRide(m_object, appearance.GetNativeObject());
}

bool FECustomizationRecordView::ReadInstalledPart(std::size_t slot, std::int16_t& partIndex) const
{
    partIndex = -1;
    if (slot >= Profile::PartSlotCount || !GameMemory::IsReadable(m_object, mw05::layout::FECustomizationRecordStride))
    {
        return false;
    }
    partIndex = mw05::GetField<std::int16_t>(m_object, Profile::InstalledParts + slot * sizeof(std::int16_t));
    return true;
}

bool FECustomizationRecordView::TryWriteInstalledParts(CarAppearanceView appearance) const
{
    if (!GameMemory::IsReadable(m_object, mw05::layout::FECustomizationRecordStride) || IsFree() || !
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
