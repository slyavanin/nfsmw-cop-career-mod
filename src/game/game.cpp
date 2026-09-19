#include "game/game.hpp"

namespace cpa
{
namespace
{
CGame gameInstance;
}

void CGame::RefreshWorld()
{
    const auto previousGeneration = pWorld->GetGeneration();
    pWorld->Refresh();
    if (previousGeneration && previousGeneration != pWorld->GetGeneration())
    {
        // Only sidecar state is reset here. Native pursuit/SoundAI detach
        // remains in the post-AICopManager callback that owns its safe phase.
        pRace->OnWorldUnloading();
        pPursuit->Pursuit().ResetTargets();
    }
    pRace->SynchronizeRaceLifecycle();
}

CGame* const g_pGame = &gameInstance;
} // namespace cpa
