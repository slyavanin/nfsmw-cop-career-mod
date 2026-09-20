#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
using nfs::GRaceStatusView;
using nfs::ISimableView;
using nfs::IVehicleView;

using namespace cpa::hooks;

bool CPlatformSystem::EnsurePoliceCareerIconResource()
{
    return g_pGame->pResources->IsInstalled() && g_pGame->pResources->EnsurePoliceCareerIconQueued();
}
} // namespace cpa::runtime
