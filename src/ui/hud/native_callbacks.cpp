#include "platform/sdk.hpp"
#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
void NFSMOD_THISCALL CPlatformSystem::HookHudTick(
    native::HudWidgetArray* self,
    std::uint32_t argument1,
    std::uint32_t argument2
)
{
    g_pGame->OnHudTick(self, argument1, argument2);
}

void* NFSMOD_FASTCALL CPlatformSystem::HookHudPackageLoad(
    void* manager,
    void*,
    const char* packageName,
    std::uint32_t category
)
{
    return g_pGame->pUI->pHUD->OnHudPackageLoad(manager, packageName, category);
}

void NFSMOD_THISCALL CPlatformSystem::HookMinimapTick(native::HudMinimap* self, void* player)
{
    g_pGame->pUI->pHUD->OnMinimapTick(self, player);
}

bool NFSMOD_THISCALL CPlatformSystem::HookMinimapRacerIsActive(native::IVehicle* vehicle)
{
    return g_pGame->pUI->pHUD->OnMinimapRacerIsActive(vehicle);
}

void NFSMOD_THISCALL CPlatformSystem::HookMinimapUpdatePolice(native::HudMinimap* minimap, native::IVehicle* vehicle)
{
    g_pGame->pUI->pHUD->OnMinimapUpdatePolice(minimap, vehicle);
}
} // namespace cpa::runtime
