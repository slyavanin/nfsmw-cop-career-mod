#include <NFSMODSDK/Game.MW05/Frontend/FrontendHooksAbi.h>
#include "platform/logger.hpp"
#include "platform/sdk.hpp"
#include "game/game_hook_installer.hpp"

#include <cstring>

#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>

namespace cpa::hooks
{
using namespace mw05::profile;

bool GameHookInstaller::InstallCarSelectRefreshHook()
{
    if (m_hooks.m_bCarSelectRefreshInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(mw05::address::function::CarSelectRefresh));
    constexpr std::size_t stolenSize = sizeof(kExpectedCarSelectRefreshPrologue);
    if (!GameMemory::MatchesBytes(target, kExpectedCarSelectRefreshPrologue, stolenSize))
    {
        NFSLogWarning("Car Select refresh signature mismatch; Police Motor Pool presentation disabled");
        return false;
    }

    if (!CodePatcher::InstallDetour(
        target,
        stolenSize,
        m_callbacks.HookCarSelectRefresh,
        m_hooks.m_pCarSelectRefresh,
        m_hooks.m_pCarSelectRefreshTrampoline
    ))
    {
        return false;
    }

    m_hooks.m_bCarSelectRefreshInstalled = true;
    NFSLog("Police Motor Pool Car Select refresh hook installed");
    return true;
}

bool GameHookInstaller::InstallCarSelectNotifyHook()
{
    if (m_hooks.m_bCarSelectNotifyInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(mw05::address::function::CarSelectNotify));
    constexpr std::size_t stolenSize = sizeof(kExpectedCarSelectNotifyPrologue);
    if (!GameMemory::MatchesBytes(target, kExpectedCarSelectNotifyPrologue, stolenSize))
    {
        NFSLogWarning("Car Select Notify signature mismatch; Police Motor Pool Sell guard disabled");
        return false;
    }

    auto* trampoline = CodePatcher::CreateTrampoline(target, stolenSize);
    if (!trampoline)
    {
        return false;
    }
    m_hooks.m_pCarSelectNotifyTrampoline = trampoline;
    m_hooks.m_pCarSelectNotify = reinterpret_cast<CarSelectNotifyFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(target, stolenSize, PAGE_EXECUTE_READWRITE, &oldProtect))
    {
        m_hooks.m_pCarSelectNotify = nullptr;
        m_hooks.m_pCarSelectNotifyTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    // Preserve the sixth prologue byte; this hook patches only the rel32 jump.
    CodePatcher::WriteRelativeJump(target, reinterpret_cast<const void*>(m_callbacks.HookCarSelectNotify));
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), target, stolenSize);

    m_hooks.m_bCarSelectNotifyInstalled = true;
    NFSLog("Police Motor Pool Car Select Sell guard installed");
    return true;
}

} // namespace cpa::hooks
