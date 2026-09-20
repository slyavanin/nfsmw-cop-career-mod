#include "vehicle/customization/ride.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/vehicle_customization.hpp"
#include "platform/mw05/native.hpp"
namespace cpa::nfs
{
using Profile = game::mw05::VehicleCustomization;
void RideView::Initialize(
int type) const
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
void FECustomizationRecordView::Initialize() const
{
    using Call = void(CPA_THISCALL*)(native::FECustomizationRecord*);
    GameMemory::RebasedFunction<Call>(Profile::ConstructCustomization)(m_object);
}
void FECustomizationRecordView::WriteRide(
RideView ride) const
{
    using Call = void(CPA_THISCALL*)(native::FECustomizationRecord*, const native::Ride*);
    GameMemory::RebasedFunction<Call>(Profile::WriteRide)(m_object, ride.GetNativeObject());
}
bool FECustomizationRecordView::IsFree() const
{
    return GameMemory::IsReadable(m_object, game::layout::FECustomizationRecordAllocation + 1) &&
           game::Field<std::uint8_t>(m_object, game::layout::FECustomizationRecordAllocation) ==
           game::car_record::InvalidIndex;
}
} // namespace cpa::nfs
