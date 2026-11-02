#include "platform/sdk.hpp"
#include "game/platform_system.hpp"
#include "game/game.hpp"

namespace cpa::runtime
{
void CPlatformSystem::OnPoliceCareerIconResourceCompleted(ResourceLoadResult result)
{
    g_pGame->pCareer->GetPoliceCareerMenu().OnIconResourceLoadCompleted(result);
}

void NFSMOD_THISCALL CPlatformSystem::HookCarSelectRefresh(void* self)
{
    g_pGame->pCareer->OnCarSelectRefresh(self);
}

void NFSMOD_FASTCALL CPlatformSystem::HookCarSelectNotify(
    void* self,
    void*,
    std::uint32_t message,
    void* object,
    std::uint32_t param1,
    std::uint32_t param2
)
{
    g_pGame->pCareer->OnCarSelectNotify(self, message, object, param1, param2);
}
} // namespace cpa::runtime
