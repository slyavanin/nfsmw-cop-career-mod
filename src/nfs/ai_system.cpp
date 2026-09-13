#include "nfs/ai_system.hpp"

#include "core/game_memory.hpp"
#include "core/calling_conventions.hpp"
#include "nfs/mw05/addresses.hpp"

namespace cpa::nfs
{
void CAISystem::UpdateRacerDriveTask(void* task, float dt) const
{
    using UpdateFn = void(CPA_THISCALL*)(void*, float);
    GameMemory::RebasedFunction<UpdateFn>(game::address::function::RacerDriveTaskUpdate)(task, dt);
}

CAICopManager CAISystem::GetCopManager() const
{
    return GameMemory::ImageBase() ? CAICopManager::Get() : CAICopManager{};
}

bool CAISystem::ReadPoliceRoster(
    native::AICopManager* manager,
    native::IVehicle*** data,
    int* capacity,
    int* count
) const
{
    const auto roster = CAICopManager(manager).GetPoliceVehicleRoster();
    if (!roster.IsValid())
    {
        return false;
    }
    if (data)
    {
        *data = roster.GetData();
    }
    if (capacity)
    {
        *capacity = roster.GetCapacity();
    }
    if (count)
    {
        *count = roster.GetCount();
    }
    return true;
}
} // namespace cpa::nfs
