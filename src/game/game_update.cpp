#include "game/game.hpp"

namespace cpa
{
void CGame::OnBeforeNativeHudTick(nfs::CHudWidgetArray& hud)
{
    pHUD->PrepareNativeTick();
    pPursuit->UpdateController();
    pSound->UpdatePoliceSirenBackingState();
    pSound->UpdatePlayerSirenMixer();
    pHUD->SynchronizePursuitBoard(hud);
}

void CGame::OnAfterNativeHudTick(nfs::CHudWidgetArray& hud)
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

void CGame::OnHudTick(native::HudWidgetArray* self, std::uint32_t argument1, std::uint32_t argument2)
{
    RefreshWorld();
    auto hud = pHUD->GetWidgets(self);
    OnBeforeNativeHudTick(hud);
    pPlatform->GetHooks().m_pHudTick(self, argument1, argument2);
    OnAfterNativeHudTick(hud);
}
} // namespace cpa
