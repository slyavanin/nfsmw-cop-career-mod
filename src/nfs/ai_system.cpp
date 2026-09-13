#include "nfs/ai_system.hpp"

#include "core/game_memory.hpp"

namespace cpa::nfs
{
CAICopManager CAISystem::GetCopManager() const
{
    return GameMemory::ImageBase() ? CAICopManager::Get() : CAICopManager{};
}
} // namespace cpa::nfs
