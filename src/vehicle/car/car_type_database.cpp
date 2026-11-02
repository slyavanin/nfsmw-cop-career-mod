#include "vehicle/car/car_type_database.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Abi/VehicleCustomizationFunctions.h>

namespace cpa::nfs
{
bool CarTypeDatabaseView::Find(std::uint32_t modelHash, int& carType)
{
    using Profile = mw05::abi::VehicleCustomization;
    if (!GameMemory::MatchesCode(Profile::FindCarType, Profile::FindCarTypeSignature))
    {
        return false;
    }
    const auto type = mw05::abi::vehicle_customization::functions::FindCarType(
        reinterpret_cast<void*>(GameMemory::Rebase(mw05::address::global::CarTypeDatabase)),
        modelHash
    );
    if (type < 0 || type >= Profile::InvalidCarType)
    {
        return false;
    }
    carType = type;
    return true;
}
} // namespace cpa::nfs
