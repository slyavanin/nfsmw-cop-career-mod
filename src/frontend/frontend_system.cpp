#include "frontend/frontend_system.hpp"
#include "game/game.hpp"
#include "hud/police_hud.hpp"
#include "hud/race_hud.hpp"

namespace cpa
{
namespace
{
void ToggleQuickRaceRole()
{
    auto& player = *g_pGame->pPlayer;
    player.SetQuickRaceRole(player.QuickRaceRole() == PlayerRole::Police ? PlayerRole::Racer : PlayerRole::Police);
    g_pGame->pPlatform->LogMessage(
        player.QuickRaceRole() == PlayerRole::Police
            ? "Quick Race role selected: police"
            : "Quick Race role selected: racer"
    );
}

void QuickRaceRoleText(const char*& label, const char*& value)
{
    static char labelBuffer[96]{};
    static char valueBuffer[96]{};
    const bool police = g_pGame->pPlayer->QuickRaceRole() == PlayerRole::Police;
    label = "Player role";
    value = police ? "Police" : "Racer";
    const auto& language = *g_pGame->pFrontend->pLanguage;
    if (language.IsLanguage(game::frontend_language::Russian))
    {
        if (language.EncodeText(L"Роль игрока", labelBuffer, sizeof(labelBuffer)))
        {
            label = labelBuffer;
        }
        if (language.EncodeText(police ? L"Полицейский" : L"Гонщик", valueBuffer, sizeof(valueBuffer)))
        {
            value = valueBuffer;
        }
    }
}
} // namespace

bool CFrontendSystem::OnPackageStartup(void* package, void* gameInterface)
{
    if (g_pGame->pPlatform->pMemory->IsReadable(package, game::layout::FEPackageName + sizeof(const char*)))
    {
        const char* name = game::Field<const char*>(package, game::layout::FEPackageName);
        if (g_pGame->pPlatform->pMemory->IsReadable(name, 32) && CPoliceHUD::IsServicePackage(name))
        {
            // The service frontend may stop HUD ticks immediately on entry.
            m_listeners.NotifyListeners(
                [](IFrontendListener& listener)
                {
                    listener.OnServiceFrontendOpening();
                }
            );
            if (g_pGame->pFrontend->PoliceCareerMenu().HasActivePoliceCareer())
            {
                nfs::RaceHud().SetMilestonesVisible(false);
            }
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
        const auto* name = game::Field<const char*>(package, game::layout::FEPackageName);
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
    const bool started = g_pGame->pPlatform->Hooks().m_pFEPackageStartup
                             ? g_pGame->pPlatform->Hooks().m_pFEPackageStartup(package, gameInterface)
                             : false;
    if (started && g_pGame->pPlatform->pMemory->IsReadable(package, game::layout::FEPackageName + sizeof(const char*)))
    {
        const auto* name = game::Field<const char*>(package, game::layout::FEPackageName);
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
    return m_quickRaceOptions.Install({&ToggleQuickRaceRole, &QuickRaceRoleText});
}
} // namespace cpa
