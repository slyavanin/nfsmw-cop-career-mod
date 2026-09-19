#include "frontend/frontend_system.hpp"
#include "game/game.hpp"

namespace cpa
{
bool CFrontendSystem::OnPackageStartup(void* package, void* gameInterface)
{
    if (g_pGame->pPlatform->pMemory->IsReadable(package, game::layout::FEPackageName + sizeof(const char*)))
    {
        const char* name = game::Field<const char*>(package, game::layout::FEPackageName);
        if (g_pGame->pPlatform->pMemory->IsReadable(name, 32) && g_pGame->pHUD->Hud().IsServicePackage(name))
        {
            // The service frontend may stop HUD ticks immediately on entry.
            g_pGame->pHUD->Hud().HideCustomTargetPanel();
        }
    }
    if (g_pGame->pPlatform->pMemory->IsReadable(package, game::layout::FEPackageName + sizeof(const char*)))
    {
        const char* packageName = game::Field<const char*>(package, game::layout::FEPackageName);
        if (g_pGame->pPlatform->pMemory->IsReadable(packageName, sizeof("MainMenu.fng")) && lstrcmpiA(
                packageName,
                "MainMenu.fng"
            ) == 0)
        {
            m_careerMenu.OnMainMenuPackageStartup();
            // Create the next option_N before FEPackage::Startup builds
            // renderer state. UIMain later binds this real package object
            // during BuildOptions, so the stock IconScroller owns all
            // position, scale, alpha and transition animation.
            if (m_mainMenu.IsInstalled() && !m_mainMenu.PreparePackageSlots(package))
            {
                g_pGame->pPlatform->LogMessage("MainMenu framework could not reserve pre-Startup slots");
            }
            // FEPackage::Startup runs on the frontend/main thread. Queue
            // the custom texture resource here instead of mutating the
            // ResourceFile list from the ASI initialization thread.
            if (g_pGame->pResources->IsInstalled())
            {
                g_pGame->pResources->EnsurePoliceCareerIconQueued();
            }
        }
    }
    g_pGame->pCareer->PrepareCarList(package);
    if (g_pGame->pPlatform->pMemory->IsReadable(package, game::layout::FEPackageName + sizeof(const char*)))
    {
        const auto* name = game::Field<const char*>(package, game::layout::FEPackageName);
        if (g_pGame->pPlatform->pMemory->IsReadable(name, sizeof("Car_Select.fng")))
        {
            g_pGame->pCareer->pGarage->OnPackageStarting(name);
        }
    }
    const bool started = g_pGame->pPlatform->Hooks().m_pFEPackageStartup
                             ? g_pGame->pPlatform->Hooks().m_pFEPackageStartup(package, gameInterface)
                             : false;
    if (started && g_pGame->pPlatform->pMemory->IsReadable(package, game::layout::FEPackageName + sizeof(const char*)))
    {
        const auto* name = game::Field<const char*>(package, game::layout::FEPackageName);
        if (g_pGame->pPlatform->pMemory->IsReadable(name, sizeof("Car_Select.fng")))
        {
            m_dialog.OnPackageReady(name);
            g_pGame->pCareer->pGarage->OnPackageReady(name);
        }
    }
    if (started)
    {
        g_pGame->pPhone->Update();
    }
    return started;
}
} // namespace cpa
