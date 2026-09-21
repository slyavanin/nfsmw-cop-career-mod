#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
using nfs::GRaceStatusView;
using nfs::ISimableView;
using nfs::IVehicleView;

using namespace cpa::hooks;

void CPA_THISCALL CPlatformSystem::HookHudTick(
    native::HudWidgetArray* self,
    std::uint32_t argument1,
    std::uint32_t argument2
)
{
    g_pGame->pHUD->OnHudTick(self, argument1, argument2);
}

void* CPA_FASTCALL CPlatformSystem::HookHudPackageLoad(
    void* manager,
    void*,
    const char* packageName,
    std::uint32_t category
)
{
    return g_pGame->pHUD->OnHudPackageLoad(manager, packageName, category);
}

void CPA_THISCALL CPlatformSystem::HookMinimapTick(native::HudMinimap* self, void* player)
{
    g_pGame->pHUD->OnMinimapTick(self, player);
}

bool CPA_THISCALL CPlatformSystem::HookMinimapRacerIsActive(native::IVehicle* vehicle)
{
    return g_pGame->pHUD->OnMinimapRacerIsActive(vehicle);
}

void CPA_THISCALL CPlatformSystem::HookMinimapUpdatePolice(native::HudMinimap* minimap, native::IVehicle* vehicle)
{
    g_pGame->pHUD->OnMinimapUpdatePolice(minimap, vehicle);
}
} // namespace cpa::runtime
