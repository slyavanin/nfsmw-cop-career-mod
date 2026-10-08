#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
using nfs::GRaceStatusView;
using nfs::ISimableView;
using nfs::IVehicleView;

using namespace cpa::hooks;

void CPA_THISCALL CPlatformSystem::HookCopManagerUpdate(native::AICopManager* manager)
{
    g_pGame->pPursuit->OnCopManagerUpdate(manager);
}

int CPA_THISCALL CPlatformSystem::HookPursuitSupportRequest(native::IPursuit* pursuit)
{
    return g_pGame->pPursuit->pBackup->OnPursuitSupportRequest(pursuit);
}

native::Attrib::Gen::pursuitlevels* CPA_THISCALL CPlatformSystem::HookContingentProfile(void* pursuitPrimary)
{
    auto* pursuit = reinterpret_cast<native::IPursuit*>(
        static_cast<std::uint8_t*>(pursuitPrimary) + game::layout::PursuitInterfaceOffset);
    return g_pGame->pPursuit->pBackup->GetContingentProfile(pursuit);
}

bool CPA_THISCALL CPlatformSystem::HookContingentUsesHeatBudget(native::IPursuit* pursuit)
{
    return g_pGame->pPursuit->pBackup->UsesContingentHeatBudget(pursuit);
}

const char* CPA_THISCALL CPlatformSystem::HookPursuitCopRequest(native::IPursuit* pursuit)
{
    const char* model = g_pGame->pPlatform->GetHooks().m_pPursuitCopRequest(pursuit);
    g_pGame->pPursuit->pBackup->ObserveCopRequest(pursuit, model);
    return model;
}

bool CPA_THISCALL CPlatformSystem::HookPlacePursuitCop(
    native::AICopManager* manager,
    native::IPursuit* pursuit,
    native::IVehicle* vehicle
)
{
    const bool placed = g_pGame->pPlatform->GetHooks().m_pPlacePursuitCop(manager, pursuit, vehicle);
    g_pGame->pPursuit->pBackup->ObserveCopPlacement(pursuit, placed);
    return placed;
}

void CPA_THISCALL CPlatformSystem::HookStartCopPursuit(
    native::IPursuitAI* self,
    native::AITarget* requestedTarget,
    native::ISimable* requestedSimable
)
{
    g_pGame->pPursuit->OnStartCopPursuit(self, requestedTarget, requestedSimable);
}

void CPA_CDECL CPlatformSystem::HookScriptSpawnCop(
    void* requestedElement,
    const char* vehicleName,
    bool inPursuit,
    bool roadBlock
)
{
    g_pGame->pPursuit->OnScriptSpawnCop(requestedElement, vehicleName, inPursuit, roadBlock);
}

void CPA_THISCALL CPlatformSystem::HookVehicleForceStopOff(native::IVehicle* vehicle, std::uint32_t flags)
{
    g_pGame->pPursuit->OnVehicleForceStopOff(vehicle, flags);
}
} // namespace cpa::runtime
