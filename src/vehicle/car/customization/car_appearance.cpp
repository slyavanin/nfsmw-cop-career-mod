#include "vehicle/car/customization/car_appearance.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/vehicle_customization_functions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
using Profile = game::mw05::VehicleCustomization;

void CarAppearanceView::Initialize(int type) const
{
    vehicle_customization::functions::InitializeRide(m_object, type, 2, 0, 0);
}

void CarAppearanceView::RandomizeParts() const
{
    vehicle_customization::functions::RandomizeParts(m_object);
}

void CarAppearanceView::RandomizePaint() const
{
    vehicle_customization::functions::RandomizePaint(m_object);
}

bool CarAppearanceView::ReadCarType(int& type) const
{
    type = Profile::InvalidCarType;
    if (!GameMemory::IsReadable(m_object, Profile::RideSize))
    {
        return false;
    }
    type = game::GetField<int>(m_object, Profile::RideCarType);
    return type >= 0 && type < Profile::InvalidCarType;
}

bool CarAppearanceView::ReadPart(std::size_t slot, const native::CarPart*& part) const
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

} // namespace cpa::nfs
