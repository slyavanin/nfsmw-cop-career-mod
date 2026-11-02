#include <NFSMWSDK/Game.MW05/AudioObjects.h>

#include <NFSMWSDK/Core/GameMemory.h>
#include <NFSMWSDK/Game.MW05/Addresses.h>

namespace NFSMWSDK::MW05
{
SimulationClock* SimulationClock::Get()
{
    auto** slot = reinterpret_cast<SimulationClock**>(GameMemory::Rebase(address::global::SimulationClock));
    if (!GameMemory::IsReadable(slot) || !*slot || !GameMemory::IsReadable(*slot, MinimumReadableSize))
    {
        return nullptr;
    }
    return *slot;
}
} // namespace NFSMWSDK::MW05
