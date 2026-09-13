#include "nfs/mw05/audio_objects.hpp"

#include "core/game_memory.hpp"
#include "nfs/mw05/addresses.hpp"

namespace game
{
SimulationClock* SimulationClock::Get()
{
    auto** slot = reinterpret_cast<SimulationClock**>(
        cpa::GameMemory::Rebase(address::global::SimulationClock));
    if (!cpa::GameMemory::IsReadable(slot) || !*slot ||
        !cpa::GameMemory::IsReadable(*slot, MinimumReadableSize))
    {
        return nullptr;
    }
    return *slot;
}
} // namespace game
