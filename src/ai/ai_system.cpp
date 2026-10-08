#include "ai/ai_system.hpp"

#include "platform/game_memory.hpp"

namespace cpa::nfs
{
CAICopManager CAISystem::GetCopManager() const
{
    return GameMemory::GetImageBase() ? CAICopManager::Get() : CAICopManager{};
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
