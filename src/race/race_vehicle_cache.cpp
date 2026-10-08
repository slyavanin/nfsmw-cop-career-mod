#include "platform/mw05/race_vehicle_cache.hpp"
#include "race/race_vehicle_cache.hpp"
#include "platform/mw05/native.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"

namespace cpa::nfs
{
namespace
{
RaceVehicleCache::RetainVehicle retainVehicle = nullptr;

enum class CacheDecision : int
{
    Want = 0
};

int CPA_FASTCALL Query(void* self, void*, native::IVehicle* vehicle, void* requester)
{
    if (retainVehicle && retainVehicle(IVehicleView(vehicle)))
    {
        return static_cast<int>(CacheDecision::Want);
    }
    using QueryFn = int(CPA_THISCALL*)(void*, void*, void*);
    return GameMemory::GetRebasedFunction<QueryFn>(game::address::function::QueryRaceVehicleCache)(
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
    if (!policy || GameMemory::GetImageBase() != game::address::PreferredImageBase)
    {
        return false;
    }

    if (!GameMemory::MatchesCode(
        game::address::function::QueryRaceVehicleCache,
        game::mw05::RaceVehicleCache::QueryVehicleCacheSignature
    ))
    {
        return false;
    }
    const auto original = GameMemory::Rebase(game::address::function::QueryRaceVehicleCache);
    const auto replacement = reinterpret_cast<std::uintptr_t>(&Query);
    if (!CodePatcher::Patch(
        game::address::vtable::RaceVehicleCacheQuerySlot,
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
