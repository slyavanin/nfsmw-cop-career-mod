#include "vehicle/car_type_database.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/vehicle_customization.hpp"

namespace cpa::nfs
{
bool CarTypeDatabaseView::Find(std::uint32_t modelHash, int& carType)
{
    using Profile = game::mw05::VehicleCustomization;
    if (!GameMemory::MatchesCode(Profile::FindCarType, Profile::FindCarTypeSignature))
    {
        return false;
    }
    using Find = int(CPA_THISCALL*)(void*, std::uint32_t);
    const auto type = GameMemory::RebasedFunction<Find>(Profile::FindCarType)(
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
