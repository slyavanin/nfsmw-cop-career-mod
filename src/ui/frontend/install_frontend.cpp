#include <NFSMODSDK/Game.MW05/Frontend/FrontendHooksAbi.h>
#include "platform/logger.hpp"
#include "platform/sdk.hpp"
#include "game/game_hook_installer.hpp"

#include <cstring>

#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>

namespace cpa::hooks
{
using namespace mw05::profile;

bool GameHookInstaller::InstallFEPackageStartupHook()
{
    if (m_hooks.m_bFEPackageStartupInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(mw05::address::function::FEPackageStartup));
    constexpr std::size_t stolenSize = sizeof(kExpectedFEPackageStartupPrologue);
    if (!GameMemory::MatchesBytes(target, kExpectedFEPackageStartupPrologue, stolenSize))
    {
        NFSLogWarning("FEPackage Startup signature mismatch; frontend extensions disabled");
        return false;
    }

    if (!CodePatcher::InstallDetour(
        target,
        stolenSize,
        m_callbacks.HookFEPackageStartup,
        m_hooks.m_pFEPackageStartup,
        m_hooks.m_pFEPackageStartupTrampoline
    ))
    {
        return false;
    }

    m_hooks.m_bFEPackageStartupInstalled = true;
    NFSLog("frontend package Startup hook installed");
    return true;
}

} // namespace cpa::hooks
