#include "platform/sdk.hpp"
#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
bool NFSMOD_FASTCALL CPlatformSystem::HookFEPackageStartup(void* package, void*, void* gameInterface)
{
    return g_pGame->pUI->pFrontend->OnPackageStartup(package, gameInterface);
}
} // namespace cpa::runtime
