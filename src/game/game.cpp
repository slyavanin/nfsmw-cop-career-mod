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
    pWorld->AddListener(pWeapons);
    nfs::RaceResultsScreen::AddListener(pUI->pHUD);
    // Preserve frontend phases: dialog/HUD/garage readiness, then phone update.
    pUI->pFrontend->AddListener(pUI->pDialogs);
    pUI->pFrontend->AddListener(pUI->pHUD);
    pUI->pFrontend->AddListener(pSound);
    pUI->pFrontend->AddListener(pCareer->pGarage);
    pUI->pFrontend->AddListener(pPhone);
    pPlayer->AddListener(pUI->pHUD);
    pPlayer->AddListener(pSound);
    pPursuit->AddListener(pUI->pHUD);
    pRace->AddListener(pUI->pHUD);
    pCareer->GetPoliceCareerProfile().AddListener(pCareer);
}

CGame::~CGame()
{
    pActions->RemoveListener(pWeapons);
    pWorld->RemoveListener(pWeapons);
    pActions->RemoveListener(pPursuit);
    pCareer->GetPoliceCareerProfile().RemoveListener(pCareer);
    pRace->RemoveListener(pUI->pHUD);
    pPursuit->RemoveListener(pUI->pHUD);
    pPlayer->RemoveListener(pSound);
    pPlayer->RemoveListener(pUI->pHUD);
    pUI->pFrontend->RemoveListener(pPhone);
    pUI->pFrontend->RemoveListener(pCareer->pGarage);
    pUI->pFrontend->RemoveListener(pSound);
    pUI->pFrontend->RemoveListener(pUI->pHUD);
    pUI->pFrontend->RemoveListener(pUI->pDialogs);
    nfs::RaceResultsScreen::RemoveListener(pUI->pHUD);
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
