#include "player/player_system.hpp"
#include "game/game.hpp"

#include "core/game_memory.hpp"
#include "runtime/platform_system.hpp"
#include "nfs/frontend_database.hpp"
#include "nfs/enums/race_status_enums.hpp"

namespace cpa
{
CPlayerSystem::CPlayerSystem() :
    m_player(&runtime::CPlatformSystem::LogMessage)
{
}

nfs::ISimableView CPlayerSystem::GetSimable() const
{
    return g_pGame->pPlatform->pMemory->ImageBase() ? nfs::ISimableView::GetPlayer() : nfs::ISimableView{};
}

bool CPlayerSystem::HasPoliceRole() const
{
    const auto race = nfs::GRaceStatusView::Get();
    // Tollbooth keeps native checkpoint/time rules without changing the player's role.
    if (g_pGame->pRace->UsesStandardRacerRules() &&
        race.GetRaceType() != static_cast<int>(nfs::RaceType::Tollbooth))
    {
        return false;
    }
    const auto context = race.GetContext();
    if (context == nfs::RaceContext::Career)
    {
        return g_pGame->pFrontend->PoliceCareerMenu().HasActivePoliceCareer();
    }
    return context == nfs::RaceContext::QuickRace &&
        nfs::FrontendDatabaseView::Get().IsOfflineQuickRace() && QuickRaceRole() == PlayerRole::Police;
}

PlayerRole CPlayerSystem::QuickRaceRole() const
{
    const auto profile = nfs::FrontendDatabaseView::Get().GetUserProfile().GetNativeObject();
    return profile && profile == m_quickRaceProfile ? m_quickRaceRole : PlayerRole::Racer;
}

void CPlayerSystem::SetQuickRaceRole(PlayerRole role)
{
    const auto frontend = nfs::FrontendDatabaseView::Get();
    if (!frontend.IsOfflineQuickRace())
    {
        return;
    }
    m_quickRaceProfile = frontend.GetUserProfile().GetNativeObject();
    m_quickRaceRole = m_quickRaceProfile ? role : PlayerRole::Racer;
}

void CPlayerSystem::ResetQuickRaceRole()
{
    m_quickRaceRole = PlayerRole::Racer;
    m_quickRaceProfile = nullptr;
}
} // namespace cpa
