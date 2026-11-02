#include "platform/sdk.hpp"
#include "ui/frontend/frontend_system.hpp"
#include "platform/logger.hpp"
#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/FEngPackage.h>
#include "ui/hud/race_hud.hpp"

namespace cpa
{
namespace
{
// Use the same exclusion list on package entry and on subsequent HUD ticks:
// frontend menus can stop HUD updates before the pause check runs again.
constexpr const char* kHudBlockingPackages[] = {
    "Car_Select.fng",
    "GarageMain.fng",
    "CustomizeMain.fng",
    "ShoppingCart.fng",
    "InGameReputationOverview.fng",
    "InGameRivalChallenge.fng",
    "InGameRivalBio.fng",
    "InGameRaceSheet.fng",
    "InGameMilestones.fng",
    "InGameBounty.fng",
    "SMS_MailBoxes.fng",
    "SMS_Message.fng"
};
} // namespace

bool CFrontendSystem::IsServicePackage(const char* name)
{
    if (!name)
    {
        return false;
    }
    for (const char* package : kHudBlockingPackages)
    {
        if (!lstrcmpiA(name, package))
        {
            return true;
        }
    }
    return false;
}

bool CFrontendSystem::IsServiceScreenActive()
{
    for (const char* name : kHudBlockingPackages)
    {
        if (nfs::CFEngPackage(name).IsLoaded())
        {
            return true;
        }
    }
    return false;
}

bool CFrontendSystem::OnPackageStartup(void* package, void* gameInterface)
{
    if (g_pGame->pPlatform->pMemory->IsReadable(package, mw05::layout::FEPackageName + sizeof(const char*)))
    {
        const char* name = mw05::GetField<const char*>(package, mw05::layout::FEPackageName);
        if (g_pGame->pPlatform->pMemory->IsReadable(name, 32) && IsServicePackage(name))
        {
            // The service frontend may stop HUD ticks immediately on entry.
            m_listeners.NotifyListeners(
                [](IFrontendListener& listener)
                {
                    listener.OnServiceFrontendOpening();
                }
            );
            if (g_pGame->pCareer->HasActivePoliceCareer())
            {
                nfs::RaceHud().SetMilestonesVisible(false);
            }
        }
    }
    if (g_pGame->pPlatform->pMemory->IsReadable(package, mw05::layout::FEPackageName + sizeof(const char*)))
    {
        const char* packageName = mw05::GetField<const char*>(package, mw05::layout::FEPackageName);
        if (g_pGame->pPlatform->pMemory->IsReadable(packageName, sizeof("MainMenu.fng")) && lstrcmpiA(
                packageName,
                "MainMenu.fng"
            ) == 0)
        {
            g_pGame->pPlayer->ResetQuickRaceRole();
            g_pGame->pCareer->GetPoliceCareerMenu().OnMainMenuPackageStartup();
            // Create the next option_N before FEPackage::Startup builds
            // renderer state. UIMain later binds this real package object
            // during BuildOptions, so the stock IconScroller owns all
            // position, scale, alpha and transition animation.
            if (m_mainMenu.IsInstalled() && !m_mainMenu.PreparePackageSlots(package))
            {
                NFSLogError("MainMenu framework could not reserve pre-Startup slots");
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
    if (g_pGame->pPlatform->pMemory->IsReadable(package, mw05::layout::FEPackageName + sizeof(const char*)))
    {
        const auto* name = mw05::GetField<const char*>(package, mw05::layout::FEPackageName);
        if (g_pGame->pPlatform->pMemory->IsReadable(name, sizeof("Car_Select.fng")))
        {
            m_listeners.NotifyListeners(
                [name](IFrontendListener& listener)
                {
                    listener.OnFrontendPackageStarting(name);
                }
            );
        }
    }
    const bool started = g_pGame->pPlatform->GetHooks().m_pFEPackageStartup
                             ? g_pGame->pPlatform->GetHooks().m_pFEPackageStartup(package, gameInterface)
                             : false;
    if (started && g_pGame->pPlatform->pMemory->IsReadable(package, mw05::layout::FEPackageName + sizeof(const char*)))
    {
        const auto* name = mw05::GetField<const char*>(package, mw05::layout::FEPackageName);
        if (g_pGame->pPlatform->pMemory->IsReadable(name, sizeof("Car_Select.fng")))
        {
            m_listeners.NotifyListeners(
                [name](IFrontendListener& listener)
                {
                    listener.OnFrontendPackageReady(name);
                }
            );
        }
    }
    if (started)
    {
        m_listeners.NotifyListeners(
            [](IFrontendListener& listener)
            {
                listener.OnFrontendStartupCompleted();
            }
        );
    }
    return started;
}

} // namespace cpa
