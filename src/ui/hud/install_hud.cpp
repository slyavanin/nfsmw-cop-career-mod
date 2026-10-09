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
        WriteDebug("minimap racer filter signature mismatch; arrest and visibility filters disabled");
        return false;
    }
    m_hooks.m_bArrestedRacerMinimapInstalled = true;
    WriteDebug("native minimap racer arrest and direct visibility filters installed");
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
        WriteDebug("police minimap visibility signature mismatch; override disabled");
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
        WriteDebug("police minimap call signature mismatch; override disabled");
        return false;
    }
    m_hooks.m_bPoliceMinimapVisibilityInstalled = true;
    WriteDebug("police minimap markers enabled for patrol and pursuit");
    return true;
}

bool GameHookInstaller::InstallHudTickHook()
{
    InstallPoliceTakedownNotificationHook();
    auto** slot = reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::HudWidgetArray) + sizeof(void*));
    if (!GameMemory::IsReadable(slot))
    {
        WriteDebug("unsupported speed.exe: HUD tick vtable mismatch");
        return false;
    }
    if (*slot != reinterpret_cast<void*>(GameMemory::Rebase(game::address::function::HudWidgetArrayTick)))
    {
        if (GameMemory::IsExternalExecutableAddress(*slot))
        {
            WriteDebug("HUD tick already hooked; keeping the active controller");
            return true;
        }
        WriteDebug("unsupported speed.exe: HUD tick vtable mismatch");
        return false;
    }
    DWORD oldProtect = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtect))
    {
        WriteDebug("failed to make HUD vtable writable");
        return false;
    }
    m_hooks.m_pHudTick = reinterpret_cast<HudTickFn>(*slot);
    *slot = reinterpret_cast<void*>(m_callbacks.HookHudTick);
    DWORD ignored = 0;
    VirtualProtect(slot, sizeof(void*), oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
    WriteDebug("HUD pursuit controller hook installed");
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
        WriteDebug("HUD package-load callsite mismatch; " "custom police panel disabled");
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
    WriteDebug("HUD package sibling-load hook installed at speed.exe+0x1A6754");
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
        WriteDebug("unsupported speed.exe: minimap tick vtable mismatch");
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
    WriteDebug("police-player patrol minimap hook installed");
    return true;
}
} // namespace cpa::hooks
