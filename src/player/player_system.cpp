#include "player/player_system.hpp"
#include "platform/logger.hpp"
#include "game/game.hpp"

#include "platform/game_memory.hpp"
#include "game/platform_system.hpp"
#include "ui/frontend/frontend_database.hpp"
#include "race/race_status_enums.hpp"

namespace cpa
{
CPlayerSystem::CPlayerSystem() :
    m_player(&NFSLog)
{
}

nfs::ISimableView CPlayerSystem::GetSimable() const
{
    return g_pGame->pPlatform->pMemory->GetImageBase() ? nfs::ISimableView::GetPlayer() : nfs::ISimableView{};
}

CVehicle CPlayerSystem::GetVehicle() const
{
    return CVehicle::CreateFromSimable(GetSimable().GetNativeObject());
}

bool CPlayerSystem::HasPoliceRole() const
{
    const auto race = nfs::GRaceStatusView::Get();
    // Tollbooth keeps native checkpoint/time rules without changing the player's role.
    if (g_pGame->pRace->UsesStandardRacerRules() && race.GetRaceType() != static_cast<int>(nfs::RaceType::Tollbooth))
    {
        return false;
    }
    const auto context = race.GetContext();
    if (context == nfs::RaceContext::Career)
    {
        return g_pGame->pCareer->HasActivePoliceCareer();
    }
    return context == nfs::RaceContext::QuickRace && nfs::FrontendDatabaseView::Get().IsOfflineQuickRace() &&
           GetQuickRaceRole() == PlayerRole::Police;
}

PlayerRole CPlayerSystem::GetQuickRaceRole() const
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
