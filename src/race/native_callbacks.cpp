#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
using nfs::GRaceStatusView;
using nfs::ISimableView;
using nfs::IVehicleView;

using namespace cpa::hooks;

void CPA_THISCALL CPlatformSystem::HookRacerBustedUpdateRanks(
native::GRaceStatus* nativeStatus)
{
    g_pGame->pRace->OnRacerBustedUpdateRanks(nativeStatus);
}

void CPA_CDECL CPlatformSystem::HookKnockoutRacer(
native::ISimable* racerSimable)
{
    g_pGame->pRace->OnKnockoutRacer(racerSimable);
}

int CPA_CDECL CPlatformSystem::HookNotifyRaceFinished(
native::ISimable* racerSimable)
{
    return g_pGame->pRace->OnNotifyRaceFinished(racerSimable);
}

void CPA_THISCALL CPlatformSystem::HookRacerDriveTaskUpdate(
void* task, float dt)
{
    g_pGame->pPursuit->OnRacerDriveTaskUpdate(task, dt);
}
} // namespace cpa::runtime
