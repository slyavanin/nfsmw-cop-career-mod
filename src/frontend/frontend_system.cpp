#include "frontend/frontend_database.hpp"
#include "frontend/frontend_system.hpp"
#include "game/game.hpp"
#include "hud/police_hud.hpp"
#include "hud/race_hud.hpp"

namespace cpa
{
namespace
{
bool GetQuickRacePoliceMode()
{
    return g_pGame->pPlayer->GetQuickRaceRole() == PlayerRole::Police;
}

bool CanChangeQuickRacePoliceMode()
{
    return nfs::FrontendDatabaseView::Get().IsOfflineQuickRace();
}

void SetQuickRacePoliceMode(bool enabled)
{
    auto& player = *g_pGame->pPlayer;
    player.SetQuickRaceRole(enabled ? PlayerRole::Police : PlayerRole::Racer);
    g_pGame->pPlatform->LogMessage(
        player.GetQuickRaceRole() == PlayerRole::Police
            ? "Quick Race role selected: police"
            : "Quick Race role selected: racer"
    );
}

void AddQuickRaceRoleOption(void* screen)
{
    runtime::MenuToggle toggle;
    toggle.id = "quick_race_police_mode";
    toggle.label = "Player role";
    toggle.russianLabel = L"Роль игрока";
    toggle.falseLabel = "Racer";
    toggle.russianFalseLabel = L"Гонщик";
    toggle.trueLabel = "Police";
    toggle.russianTrueLabel = L"Полицейский";
    toggle.getValue = &GetQuickRacePoliceMode;
    toggle.onChanged = &SetQuickRacePoliceMode;
    toggle.canChange = &CanChangeQuickRacePoliceMode;
    if (!g_pGame->pHUD->AddMenuToggle(screen, toggle))
    {
        g_pGame->pPlatform->LogMessage("Quick Race role toggle creation failed");
    }
}
} // namespace

bool CFrontendSystem::OnPackageStartup(void* package, void* gameInterface)
{
    if (g_pGame->pPlatform->pMemory->IsReadable(package, game::layout::FEPackageName + sizeof(const char*)))
    {
        const char* name = game::GetField<const char*>(package, game::layout::FEPackageName);
        if (g_pGame->pPlatform->pMemory->IsReadable(name, 32) && CPoliceHUD::IsServicePackage(name))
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
    if (g_pGame->pPlatform->pMemory->IsReadable(package, game::layout::FEPackageName + sizeof(const char*)))
    {
        const char* packageName = game::GetField<const char*>(package, game::layout::FEPackageName);
        if (g_pGame->pPlatform->pMemory->IsReadable(packageName, sizeof("MainMenu.fng")) && lstrcmpiA(
                packageName,
                "MainMenu.fng"
            ) == 0)
        {
            g_pGame->pPlayer->ResetQuickRaceRole();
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
        const auto* name = game::GetField<const char*>(package, game::layout::FEPackageName);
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
    if (started && g_pGame->pPlatform->pMemory->IsReadable(package, game::layout::FEPackageName + sizeof(const char*)))
    {
        const auto* name = game::GetField<const char*>(package, game::layout::FEPackageName);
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

bool CFrontendSystem::InstallQuickRaceRoleOption()
{
    return m_quickRaceOptions.Install(&AddQuickRaceRoleOption);
}
} // namespace cpa
