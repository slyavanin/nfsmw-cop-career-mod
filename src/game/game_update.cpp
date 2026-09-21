#include "game/game.hpp"

namespace cpa
{
void CGame::BeforeNativeHudTick(
    nfs::CHudWidgetArray& hud)
{
    pHUD->PrepareNativeTick();
    pPursuit->UpdateController();
    pSound->UpdatePoliceSirenBackingState();
    pSound->UpdatePlayerSirenMixer();
    pHUD->SynchronizePursuitBoard(hud);
}

void CGame::AfterNativeHudTick(
    nfs::CHudWidgetArray& hud)
{
    RefreshWorld();
    pPhone->Update();
    // The native HUD pass can replace the pursuit board's local-player model.
    pHUD->SynchronizePursuitBoard(hud);
    // A transition can stop further HUD ticks. Detach in this same safe phase.
    pPursuit->ReconcileWorldAvailability();
    pSound->UpdatePlayerSirenMixer();
    if (pHUD->UpdatePresentation(hud))
    {
        // EShowResults can synchronously destroy hud. This is the final operation.
        pRace->ShowPendingPostRaceResults(hud);
    }
}

void CGame::OnHudTick(
    native::HudWidgetArray* self, std::uint32_t argument1, std::uint32_t argument2)
{
    RefreshWorld();
    auto hud = pHUD->GetWidgets(self);
    BeforeNativeHudTick(hud);
    pPlatform->Hooks().m_pHudTick(self, argument1, argument2);
    AfterNativeHudTick(hud);
}
} // namespace cpa
