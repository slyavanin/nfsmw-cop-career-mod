#include "player/player_system.hpp"
#include "game/game.hpp"

#include "core/game_memory.hpp"
#include "runtime/platform_system.hpp"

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

bool CPlayerSystem::IsDrivingSessionActive() const
{
    return g_pGame->pRace->GetStatus().IsDrivingSessionActive();
}
} // namespace cpa
