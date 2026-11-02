#include "vehicle/car/customization/car_appearance.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Abi/VehicleCustomizationFunctions.h>
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
using Profile = mw05::abi::VehicleCustomization;

void CarAppearanceView::Initialize(int type) const
{
    mw05::abi::vehicle_customization::functions::InitializeRide(m_object, type, 2, 0, 0);
}

void CarAppearanceView::RandomizeParts() const
{
    mw05::abi::vehicle_customization::functions::RandomizeParts(m_object);
}

void CarAppearanceView::RandomizePaint() const
{
    mw05::abi::vehicle_customization::functions::RandomizePaint(m_object);
}

bool CarAppearanceView::ReadCarType(int& type) const
{
    type = Profile::InvalidCarType;
    if (!GameMemory::IsReadable(m_object, Profile::RideSize))
    {
        return false;
    }
    type = mw05::GetField<int>(m_object, Profile::RideCarType);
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
    part = mw05::abi::vehicle_customization::functions::GetRidePart(m_object, static_cast<unsigned>(slot));
    return true;
}

} // namespace cpa::nfs
