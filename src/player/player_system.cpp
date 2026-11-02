#include "player/player_system.hpp"
#include "platform/logger.hpp"
#include "game/game.hpp"

#include "platform/sdk.hpp"
#include "game/platform_system.hpp"
#include <NFSMODSDK/Game.MW05/Frontend/FrontendDatabase.h>
#include <NFSMODSDK/Game.MW05/Race/RaceStatusEnums.h>

namespace cpa
{
CPlayerSystem::CPlayerSystem() :
    m_player(&NFSLog)
{
}

nfs::ISimable CPlayerSystem::GetSimable() const
{
    return g_pGame->pPlatform->pMemory->GetImageBase() ? nfs::ISimable::GetPlayer() : nfs::ISimable{};
}

CVehicle CPlayerSystem::GetVehicle() const
{
    return CVehicle::CreateFromSimable(GetSimable().GetNativeObject());
}

bool CPlayerSystem::HasPoliceRole() const
{
    const auto race = nfs::GRaceStatus::Get();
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
    return context == nfs::RaceContext::QuickRace && nfs::FrontendDatabase::Get().IsOfflineQuickRace() &&
           GetQuickRaceRole() == PlayerRole::Police;
}

PlayerRole CPlayerSystem::GetQuickRaceRole() const
{
    const auto profile = nfs::FrontendDatabase::Get().GetUserProfile().GetNativeObject();
    return profile && profile == m_quickRaceProfile ? m_quickRaceRole : PlayerRole::Racer;
}

void CPlayerSystem::SetQuickRaceRole(PlayerRole role)
{
    const auto frontend = nfs::FrontendDatabase::Get();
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
