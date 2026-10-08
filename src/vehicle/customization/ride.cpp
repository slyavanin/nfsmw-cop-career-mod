#include "vehicle/customization/ride.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/vehicle_customization_functions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::VehicleCustomization;

void RideView::Initialize(int type) const
{
    vehicle_customization::functions::InitializeRide(m_object, type, 2, 0, 0);
}

void RideView::RandomizeParts() const
{
    vehicle_customization::functions::RandomizeParts(m_object);
}

void RideView::RandomizePaint() const
{
    vehicle_customization::functions::RandomizePaint(m_object);
}

bool RideView::ReadCarType(int& type) const
{
    type = Profile::InvalidCarType;
    if (!GameMemory::IsReadable(m_object, Profile::RideSize))
    {
        return false;
    }
    type = game::GetField<int>(m_object, Profile::RideCarType);
    return type >= 0 && type < Profile::InvalidCarType;
}

bool RideView::ReadPart(std::size_t slot, const native::CarPart*& part) const
{
    part = nullptr;
    if (slot >= Profile::PartSlotCount || !GameMemory::IsReadable(m_object, Profile::RideSize) || !
        GameMemory::MatchesCode(Profile::GetRidePart, Profile::GetRidePartSignature))
    {
        return false;
    }
    part = vehicle_customization::functions::GetRidePart(m_object, static_cast<unsigned>(slot));
    return true;
}

void FECustomizationRecordView::Initialize() const
{
    vehicle_customization::functions::ConstructCustomization(m_object);
}

bool FECustomizationRecordView::IsFree() const
{
    return GameMemory::IsReadable(m_object, game::layout::FECustomizationRecordAllocation + 1) && game::GetField<
               std::uint8_t>(m_object, game::layout::FECustomizationRecordAllocation) == game::car_record::InvalidIndex;
}

void FECustomizationRecordView::WriteRide(RideView ride) const
{
    vehicle_customization::functions::WriteRide(m_object, ride.GetNativeObject());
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

bool FECustomizationRecordView::TryWriteInstalledParts(RideView ride) const
{
    if (!GameMemory::IsReadable(m_object, game::layout::FECustomizationRecordStride) || IsFree() || !
        GameMemory::IsReadable(ride.GetNativeObject(), Profile::RideSize) || !GameMemory::MatchesCode(
            Profile::WriteRide,
            Profile::WriteRideSignature
        ))
    {
        return false;
    }
    // Native 56F2F0 writes exactly the 139 int16 part slots; do not reinitialize
    // the record here, as that would release its allocation handle.
    WriteRide(ride);
    return true;
}
} // namespace cpa::nfs
