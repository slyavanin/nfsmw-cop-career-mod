#include "vehicle/car/car_type_database.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/vehicle_customization_functions.hpp"

namespace cpa::nfs
{
bool CarTypeDatabaseView::Find(std::uint32_t modelHash, int& carType)
{
    using Profile = game::mw05::VehicleCustomization;
    if (!GameMemory::MatchesCode(Profile::FindCarType, Profile::FindCarTypeSignature))
    {
        return false;
    }
    const auto type = vehicle_customization::functions::FindCarType(
        reinterpret_cast<void*>(GameMemory::Rebase(game::address::global::CarTypeDatabase)),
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
