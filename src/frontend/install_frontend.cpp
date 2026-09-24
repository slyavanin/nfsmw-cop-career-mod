#include "platform/mw05/frontend_hooks.hpp"
#include "platform/x86.hpp"
#include "game/game_hook_installer.hpp"

#include <cstring>

#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/executable_profile.hpp"

namespace cpa::hooks
{
using namespace cpa::profile;

bool GameHookInstaller::InstallArrestedRacerMinimapHook()
{
    if (m_hooks.m_bArrestedRacerMinimapInstalled)
    {
        return true;
    }
    // Only the racer marker list's IsActive call is redirected. Native
    // code skips this vehicle, packs remaining markers, then hides unused slots.

    std::uint8_t replacement[] = {x86::CallRelative, 0, 0, 0, 0, x86::Nop};
    constexpr auto address = game::address::callsite::MinimapRacerIsActive;
    const auto displacement = reinterpret_cast<std::intptr_t>(m_callbacks.HookMinimapRacerIsActive) - static_cast<
                                  std::intptr_t>(GameMemory::Rebase(address) + x86::RelativeBranchSize);
    std::memcpy(replacement + 1, &displacement, sizeof(displacement));
    if (!CodePatcher::Patch(
        address,
        game::mw05::FrontendHooks::MinimapRacerIsActiveSignature,
        replacement,
        sizeof(game::mw05::FrontendHooks::MinimapRacerIsActiveSignature),
        false
    ))
    {
        DebugWrite("minimap racer filter signature mismatch; arrest and visibility filters disabled");
        return false;
    }
    m_hooks.m_bArrestedRacerMinimapInstalled = true;
    DebugWrite("native minimap racer arrest and direct visibility filters installed");
    return true;
}

bool GameHookInstaller::InstallPoliceMinimapVisibilityHook()
{
    if (m_hooks.m_bPoliceMinimapVisibilityInstalled)
    {
        return true;
    }

    const auto* gateAddress = reinterpret_cast<const void*>(GameMemory::Rebase(
        game::address::function::MinimapPoliceVisibilityGate
    ));
    if (!GameMemory::MatchesBytes(gateAddress, game::mw05::FrontendHooks::MinimapPoliceVisibilityGateSignature))
    {
        DebugWrite("police minimap visibility signature mismatch; override disabled");
        return false;
    }

    std::uint8_t replacement[] = {x86::CallRelative, 0, 0, 0, 0};
    constexpr auto address = game::address::callsite::MinimapUpdatePolice;
    const auto displacement = reinterpret_cast<std::intptr_t>(m_callbacks.HookMinimapUpdatePolice) - static_cast<
                                  std::intptr_t>(GameMemory::Rebase(address) + x86::RelativeBranchSize);
    std::memcpy(replacement + 1, &displacement, sizeof(displacement));
    if (!CodePatcher::Patch(
        address,
        game::mw05::FrontendHooks::MinimapUpdatePoliceSignature,
        replacement,
        sizeof(game::mw05::FrontendHooks::MinimapUpdatePoliceSignature),
        false
    ))
    {
        DebugWrite("police minimap call signature mismatch; override disabled");
        return false;
    }
    m_hooks.m_bPoliceMinimapVisibilityInstalled = true;
    DebugWrite("police minimap markers enabled for patrol and pursuit");
    return true;
}

bool GameHookInstaller::InstallHudTickHook()
{
    InstallPoliceTakedownNotificationHook();
    auto** slot = reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::HudWidgetArray) + sizeof(void*));
    if (!GameMemory::IsReadable(slot))
    {
        DebugWrite("unsupported speed.exe: HUD tick vtable mismatch");
        return false;
    }
    if (*slot != reinterpret_cast<void*>(GameMemory::Rebase(game::address::function::HudWidgetArrayTick)))
    {
        if (GameMemory::IsExternalExecutableAddress(*slot))
        {
            DebugWrite("HUD tick already hooked; keeping the active controller");
            return true;
        }
        DebugWrite("unsupported speed.exe: HUD tick vtable mismatch");
        return false;
    }
    DWORD oldProtect = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtect))
    {
        DebugWrite("failed to make HUD vtable writable");
        return false;
    }
    m_hooks.m_pHudTick = reinterpret_cast<HudTickFn>(*slot);
    *slot = reinterpret_cast<void*>(m_callbacks.HookHudTick);
    DWORD ignored = 0;
    VirtualProtect(slot, sizeof(void*), oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
    DebugWrite("HUD pursuit controller hook installed");
    return true;
}

bool GameHookInstaller::InstallFEPackageStartupHook()
{
    if (m_hooks.m_bFEPackageStartupInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::FEPackageStartup));
    constexpr std::size_t stolenSize = sizeof(kExpectedFEPackageStartupPrologue);
    if (!GameMemory::MatchesBytes(target, kExpectedFEPackageStartupPrologue, stolenSize))
    {
        DebugWrite("FEPackage Startup signature mismatch; frontend extensions disabled");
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
    DebugWrite("frontend package Startup hook installed");
    return true;
}

bool GameHookInstaller::InstallCarSelectRefreshHook()
{
    if (m_hooks.m_bCarSelectRefreshInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::CarSelectRefresh));
    constexpr std::size_t stolenSize = sizeof(kExpectedCarSelectRefreshPrologue);
    if (!GameMemory::MatchesBytes(target, kExpectedCarSelectRefreshPrologue, stolenSize))
    {
        DebugWrite("Car Select refresh signature mismatch; Police Motor Pool presentation disabled");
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
    DebugWrite("Police Motor Pool Car Select refresh hook installed");
    return true;
}

bool GameHookInstaller::InstallCarSelectNotifyHook()
{
    if (m_hooks.m_bCarSelectNotifyInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::CarSelectNotify));
    constexpr std::size_t stolenSize = sizeof(kExpectedCarSelectNotifyPrologue);
    if (!GameMemory::MatchesBytes(target, kExpectedCarSelectNotifyPrologue, stolenSize))
    {
        DebugWrite("Car Select Notify signature mismatch; Police Motor Pool Sell guard disabled");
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
    DebugWrite("Police Motor Pool Car Select Sell guard installed");
    return true;
}

bool GameHookInstaller::InstallHudPackageLoadHook()
{
    if (m_hooks.m_bHudPackageLoadInstalled)
    {
        return true;
    }
    auto* call = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::callsite::HudPackageLoad));
    if (!GameMemory::MatchesBytes(call, kExpectedHudPackageLoadCall))
    {
        DebugWrite("HUD package-load callsite mismatch; " "custom police panel disabled");
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(call, sizeof(kExpectedHudPackageLoadCall), PAGE_EXECUTE_READWRITE, &oldProtect))
    {
        return false;
    }
    call[0] = x86::CallRelative;
    const std::int32_t displacement = reinterpret_cast<std::intptr_t>(m_callbacks.HookHudPackageLoad) - reinterpret_cast
                                      <std::intptr_t>(call + x86::RelativeBranchSize);
    std::memcpy(call + 1, &displacement, sizeof(displacement));
    DWORD ignored = 0;
    VirtualProtect(call, sizeof(kExpectedHudPackageLoadCall), oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), call, sizeof(kExpectedHudPackageLoadCall));
    m_hooks.m_bHudPackageLoadInstalled = true;
    DebugWrite("HUD package sibling-load hook installed at speed.exe+0x1A6754");
    return true;
}

bool GameHookInstaller::InstallMinimapTickHook()
{
    if (m_hooks.m_bMinimapInstalled)
    {
        return true;
    }
    auto** slot = reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::HudMinimap) + sizeof(void*));
    if (!GameMemory::IsReadable(slot) || *slot != reinterpret_cast<void*>(GameMemory::Rebase(
            game::address::function::HudMinimapTick
        )))
    {
        DebugWrite("unsupported speed.exe: minimap tick vtable mismatch");
        return false;
    }
    DWORD oldProtect = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtect))
    {
        return false;
    }
    m_hooks.m_pMinimapTick = reinterpret_cast<MinimapTickFn>(*slot);
    *slot = reinterpret_cast<void*>(m_callbacks.HookMinimapTick);
    DWORD ignored = 0;
    VirtualProtect(slot, sizeof(void*), oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
    m_hooks.m_bMinimapInstalled = true;
    DebugWrite("police-player patrol minimap hook installed");
    return true;
}
} // namespace cpa::hooks
