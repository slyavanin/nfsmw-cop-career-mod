#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
using nfs::GRaceStatus;
using nfs::ISimable;
using nfs::IVehicle;

using namespace cpa::hooks;

bool CPlatformSystem::EnsurePoliceCareerIconResource()
{
    return g_pGame->pResources->IsInstalled() && g_pGame->pResources->EnsurePoliceCareerIconQueued();
}
} // namespace cpa::runtime
