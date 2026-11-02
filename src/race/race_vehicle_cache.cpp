#include <NFSMODSDK/Game.MW05/Race/RaceVehicleCacheAbi.h>
#include "race/race_vehicle_cache.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include "platform/sdk.hpp"

namespace cpa::nfs
{
namespace
{
RaceVehicleCache::RetainVehicle retainVehicle = nullptr;

enum class CacheDecision : int
{
    Want = 0
};

int NFSMOD_FASTCALL Query(void* self, void*, native::IVehicle* vehicle, void* requester)
{
    if (retainVehicle && retainVehicle(IVehicle(vehicle)))
    {
        return static_cast<int>(CacheDecision::Want);
    }
    using QueryFn = int(NFSMOD_THISCALL*)(void*, void*, void*);
    return GameMemory::GetRebasedFunction<QueryFn>(mw05::address::function::QueryRaceVehicleCache)(
        self,
        vehicle,
        requester
    );
}
} // namespace
bool RaceVehicleCache::InstallRetentionPolicy(RetainVehicle policy)
{
    if (retainVehicle)
    {
        return retainVehicle == policy;
    }
    if (!policy || GameMemory::GetImageBase() != mw05::address::PreferredImageBase)
    {
        return false;
    }

    if (!GameMemory::MatchesCode(
        mw05::address::function::QueryRaceVehicleCache,
        mw05::abi::RaceVehicleCache::QueryVehicleCacheSignature
    ))
    {
        return false;
    }
    const auto original = GameMemory::Rebase(mw05::address::function::QueryRaceVehicleCache);
    const auto replacement = reinterpret_cast<std::uintptr_t>(&Query);
    if (!CodePatcher::Patch(
        mw05::address::vtable::RaceVehicleCacheQuerySlot,
        reinterpret_cast<const std::uint8_t*>(&original),
        reinterpret_cast<const std::uint8_t*>(&replacement),
        sizeof(void*),
        false
    ))
    {
        return false;
    }
    retainVehicle = policy;
    return true;
}
} // namespace cpa::nfs
