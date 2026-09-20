#include "game/game.hpp"

namespace cpa
{
namespace
{
CGame gameInstance;
}

CGame::CGame()
{
    pWorld->AddListener(pRace);
    pWorld->AddListener(pPursuit);
    nfs::RaceResultsScreen::AddListener(pHUD);
}

CGame::~CGame()
{
    nfs::RaceResultsScreen::RemoveListener(pHUD);
    pWorld->RemoveListener(pPursuit);
    pWorld->RemoveListener(pRace);
}

void CGame::RefreshWorld()
{
    pWorld->Refresh();
    pRace->SynchronizeRaceLifecycle();
}

CGame* const g_pGame = &gameInstance;
} // namespace cpa
