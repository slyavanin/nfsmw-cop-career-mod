#include "game/game.hpp"

namespace cpa::runtime
{
void CPursuitSystem::RegisterActions()
{
    const auto key = CInputSystem::FromVirtualKey(g_pGame->pPlatform->Configuration().m_nPursuitKey);
    m_startPursuitAction = g_pGame->pActions->RegisterPress(
        "COPACTION_START_PURSUIT", key, this, &CPursuitSystem::OnActionStartPursuit
    );
    if (m_startPursuitAction == EAction::NULL_ACTION)
        g_pGame->pPlatform->DebugWrite("start pursuit action registration failed or binding disabled");
}

void CPursuitSystem::OnActionStartPursuit(const ActionEvent& event)
{
    if (event.source.slot != 0 ||
        !g_pGame->pPlayer->HasPoliceRole() || g_pGame->pWorld->IsLoading() ||
        g_pGame->pSound->IsGameAudioPaused()) return;
    m_startPursuitRequested = true;
    m_startPursuitSerial = g_pGame->pActions->UpdateSerial();
    m_startPursuitGeneration = g_pGame->pWorld->GetGeneration();
    m_startPursuitSource = event.source;
}

void CPursuitSystem::OnActionsReset(const ActionSource& source)
{
    if (source.queueId == m_startPursuitSource.queueId) ClearStartPursuitRequest();
}

bool CPursuitSystem::ConsumeStartPursuitRequest()
{
    const bool requested = m_startPursuitRequested;
    m_startPursuitRequested = false;
    return requested && m_startPursuitSerial == g_pGame->pActions->UpdateSerial() &&
           m_startPursuitGeneration == g_pGame->pWorld->GetGeneration() &&
           !g_pGame->pWorld->IsLoading() && !g_pGame->pSound->IsGameAudioPaused();
}

} // namespace cpa::runtime
