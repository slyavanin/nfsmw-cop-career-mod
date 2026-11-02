#include "platform/sdk.hpp"
#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
using nfs::GRaceStatusView;
using nfs::ISimableView;
using nfs::IVehicleView;

using namespace cpa::hooks;

void NFSMOD_THISCALL CPlatformSystem::HookCopManagerUpdate(native::AICopManager* manager)
{
    g_pGame->pPursuit->OnCopManagerUpdate(manager);
}

int NFSMOD_THISCALL CPlatformSystem::HookPursuitSupportRequest(native::IPursuit* pursuit)
{
    return g_pGame->pPursuit->pBackup->OnPursuitSupportRequest(pursuit);
}

bool NFSMOD_THISCALL CPlatformSystem::HookPlaceRoadblock(
    native::AICopManager* manager, native::IPursuit* pursuit, int request,
    const void* position, const void* placementContext)
{
    auto* roadblocks = g_pGame->pPursuit->pRoadblocks;
    const bool scoped = roadblocks->BeginPlacement(manager, pursuit, request);
    const bool placed = g_pGame->pPlatform->GetHooks().m_pPlaceRoadblock(
        manager, pursuit, request, position, placementContext);
    if (scoped) roadblocks->CompletePlacement(placed);
    return placed;
}

bool NFSMOD_THISCALL CPlatformSystem::HookVehicleSpawningEnabled(void* service, bool isDespawn)
{
    const bool nativeResult = g_pGame->pPlatform->GetHooks().m_pVehicleSpawningEnabled(service, isDespawn);
    return g_pGame->pPursuit->pRoadblocks->AllowVehicleSpawning(service, isDespawn, nativeResult);
}

bool NFSMOD_CDECL CPlatformSystem::KeepRoadblockCar(native::AICopManager* manager, native::IVehicle* vehicle)
{
    return g_pGame->pPursuit->pRoadblocks->ProtectRoadblockVehicle(manager, vehicle);
}

native::Attrib::Gen::pursuitlevels* NFSMOD_THISCALL CPlatformSystem::HookContingentProfile(void* pursuitPrimary)
{
    auto* pursuit = reinterpret_cast<native::IPursuit*>(
        static_cast<std::uint8_t*>(pursuitPrimary) + mw05::layout::PursuitInterfaceOffset);
    return g_pGame->pPursuit->pBackup->GetContingentProfile(pursuit);
}

bool NFSMOD_THISCALL CPlatformSystem::HookContingentUsesHeatBudget(native::IPursuit* pursuit)
{
    return g_pGame->pPursuit->pBackup->UsesContingentHeatBudget(pursuit);
}

const char* NFSMOD_THISCALL CPlatformSystem::HookPursuitCopRequest(native::IPursuit* pursuit)
{
    const char* model = g_pGame->pPlatform->GetHooks().m_pPursuitCopRequest(pursuit);
    g_pGame->pPursuit->pBackup->ObserveCopRequest(pursuit, model);
    return model;
}

bool NFSMOD_THISCALL CPlatformSystem::HookPlacePursuitCop(
    native::AICopManager* manager,
    native::IPursuit* pursuit,
    native::IVehicle* vehicle
)
{
    const bool placed = g_pGame->pPlatform->GetHooks().m_pPlacePursuitCop(manager, pursuit, vehicle);
    g_pGame->pPursuit->pBackup->ObserveCopPlacement(pursuit, placed);
    return placed;
}

void NFSMOD_THISCALL CPlatformSystem::HookStartCopPursuit(
    native::IPursuitAI* self,
    native::AITarget* requestedTarget,
    native::ISimable* requestedSimable
)
{
    g_pGame->pPursuit->OnStartCopPursuit(self, requestedTarget, requestedSimable);
}

void NFSMOD_CDECL CPlatformSystem::HookScriptSpawnCop(
    void* requestedElement,
    const char* vehicleName,
    bool inPursuit,
    bool roadBlock
)
{
    g_pGame->pPursuit->OnScriptSpawnCop(requestedElement, vehicleName, inPursuit, roadBlock);
}

void NFSMOD_THISCALL CPlatformSystem::HookVehicleForceStopOff(native::IVehicle* vehicle, std::uint32_t flags)
{
    g_pGame->pPursuit->OnVehicleForceStopOff(vehicle, flags);
}
} // namespace cpa::runtime
