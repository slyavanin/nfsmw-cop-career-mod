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
    // Preserve frontend phases: dialog/HUD/garage readiness, then phone update.
    pFrontend->AddListener(pFrontend->pDialog);
    pFrontend->AddListener(pHUD);
    pFrontend->AddListener(pSound);
    pFrontend->AddListener(pCareer->pGarage);
    pFrontend->AddListener(pPhone);
    pPlayer->AddListener(pHUD);
    pPlayer->AddListener(pSound);
    pPursuit->AddListener(pHUD);
    pRace->AddListener(pHUD);
    pCareer->GetPoliceCareerProfile().AddListener(pCareer);
}

CGame::~CGame()
{
    pActions->RemoveListener(pPursuit);
    pCareer->GetPoliceCareerProfile().RemoveListener(pCareer);
    pRace->RemoveListener(pHUD);
    pPursuit->RemoveListener(pHUD);
    pPlayer->RemoveListener(pSound);
    pPlayer->RemoveListener(pHUD);
    pFrontend->RemoveListener(pPhone);
    pFrontend->RemoveListener(pCareer->pGarage);
    pFrontend->RemoveListener(pSound);
    pFrontend->RemoveListener(pHUD);
    pFrontend->RemoveListener(pFrontend->pDialog);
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
