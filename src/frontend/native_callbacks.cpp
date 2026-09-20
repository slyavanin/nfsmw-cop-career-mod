#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
using nfs::GRaceStatusView;
using nfs::ISimableView;
using nfs::IVehicleView;

using namespace cpa::hooks;

void CPlatformSystem::OnPoliceCareerIconResourceReady()
{
    g_pGame->pFrontend->PoliceCareerMenu().OnIconResourceReady();
}

bool CPA_FASTCALL CPlatformSystem::HookFEPackageStartup(
void* package, void*, void* gameInterface)
{
    return g_pGame->pFrontend->OnPackageStartup(package, gameInterface);
}
} // namespace cpa::runtime
