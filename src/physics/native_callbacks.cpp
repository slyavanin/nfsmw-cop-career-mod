#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
using nfs::GRaceStatusView;
using nfs::ISimableView;
using nfs::IVehicleView;

using namespace cpa::hooks;

bool CPlatformSystem::CameraBarrierFilterEnabled()
{
    auto& self = *g_pGame->pPlatform;
    return self.m_config.m_bIgnoreTrackBarriers && g_pGame->pPhysics->pPlayerBarriers->IsAppliedTo(
               g_pGame->pVehicles->GetSimable(g_pGame->pPlayer->GetSimable().GetNativeObject())
           );
}
} // namespace cpa::runtime
