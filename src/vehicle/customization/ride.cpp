#include "vehicle/customization/ride.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/vehicle_customization.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::VehicleCustomization;

void RideView::Initialize(int type) const
{
    using Init = void(CPA_THISCALL*)(native::Ride*, int, int, int, int);
    GameMemory::RebasedFunction<Init>(Profile::InitRide)(m_object, type, 2, 0, 0);
}

void RideView::RandomizeParts() const
{
    using Call = void(CPA_THISCALL*)(native::Ride*);
    GameMemory::RebasedFunction<Call>(Profile::RandomParts)(m_object);
}

void RideView::RandomizePaint() const
{
    using Call = void(CPA_THISCALL*)(native::Ride*);
    GameMemory::RebasedFunction<Call>(Profile::RandomPaint)(m_object);
}

bool RideView::ReadCarType(int& type) const
{
    type = Profile::InvalidCarType;
    if (!GameMemory::IsReadable(m_object, Profile::RideSize))
    {
        return false;
    }
    type = game::Field<int>(m_object, Profile::RideCarType);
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
    using Get = const native::CarPart*(CPA_THISCALL*)(const native::Ride*, unsigned);
    part = GameMemory::RebasedFunction<Get>(Profile::GetRidePart)(m_object, static_cast<unsigned>(slot));
    return true;
}

void FECustomizationRecordView::Initialize() const
{
    using Call = void(CPA_THISCALL*)(native::FECustomizationRecord*);
    GameMemory::RebasedFunction<Call>(Profile::ConstructCustomization)(m_object);
}

bool FECustomizationRecordView::IsFree() const
{
    return GameMemory::IsReadable(m_object, game::layout::FECustomizationRecordAllocation + 1) && game::Field<
               std::uint8_t>(m_object, game::layout::FECustomizationRecordAllocation) == game::car_record::InvalidIndex;
}

void FECustomizationRecordView::WriteRide(RideView ride) const
{
    using Call = void(CPA_THISCALL*)(native::FECustomizationRecord*, const native::Ride*);
    GameMemory::RebasedFunction<Call>(Profile::WriteRide)(m_object, ride.GetNativeObject());
}

bool FECustomizationRecordView::ReadInstalledPart(std::size_t slot, std::int16_t& partIndex) const
{
    partIndex = -1;
    if (slot >= Profile::PartSlotCount || !GameMemory::IsReadable(m_object, game::layout::FECustomizationRecordStride))
    {
        return false;
    }
    partIndex = game::Field<std::int16_t>(m_object, Profile::InstalledParts + slot * sizeof(std::int16_t));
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
