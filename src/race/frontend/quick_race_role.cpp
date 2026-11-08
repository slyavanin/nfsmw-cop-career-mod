#include "platform/sdk.hpp"
#include "race/race_system.hpp"
#include "platform/logger.hpp"
#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/FrontendDatabase.h>

namespace cpa::runtime
{
namespace
{
bool GetQuickRacePoliceMode()
{
    return g_pGame->pPlayer->GetQuickRaceRole() == PlayerRole::Police;
}

bool CanChangeQuickRacePoliceMode()
{
    return nfs::FrontendDatabase::Get().IsOfflineQuickRace();
}

void SetQuickRacePoliceMode(bool enabled)
{
    auto& player = *g_pGame->pPlayer;
    player.SetQuickRaceRole(enabled ? PlayerRole::Police : PlayerRole::Racer);
    NFSLog(
        player.GetQuickRaceRole() == PlayerRole::Police
            ? "Quick Race role selected: police"
            : "Quick Race role selected: racer"
    );
}

void AddQuickRaceRoleOption(void* screen)
{
    MenuToggle toggle;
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
    if (!g_pGame->pUI->pControls->AddMenuToggle(screen, toggle))
    {
        NFSLogError("Quick Race role toggle creation failed");
    }
}
} // namespace

bool CRaceSystem::InstallQuickRaceRoleOption()
{
    return m_quickRaceOptions.Install(&AddQuickRaceRoleOption);
}
} // namespace cpa::runtime
