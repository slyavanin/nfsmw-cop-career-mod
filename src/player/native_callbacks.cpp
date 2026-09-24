#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
using nfs::GRaceStatusView;
using nfs::ISimableView;
using nfs::IVehicleView;

using namespace cpa::hooks;

void* CPA_THISCALL CPlatformSystem::HookFindInterface(void* interfaceList, void* handle)
{
    return g_pGame->pPursuit->OnFindInterface(interfaceList, handle);
}

void CPA_CDECL CPlatformSystem::RegisterPolicePlayerWithNewPursuitTask(
    native::IPursuit* pursuitTask,
    std::uint32_t nativeAddResult
)
{
    g_pGame->pPursuit->OnRegisterPolicePlayerWithNewPursuitTask(pursuitTask, nativeAddResult);
}

bool CPlatformSystem::PrepareInterfaces()
{
    return g_pGame->pPursuit->PreparePlayerInterfaceHandles();
}
} // namespace cpa::runtime
