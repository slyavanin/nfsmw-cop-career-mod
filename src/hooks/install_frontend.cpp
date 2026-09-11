#include "core/x86.hpp"
#include "hooks/game_hook_installer.hpp"

#include <cstring>

#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/executable_profile.hpp"

namespace cpa::hooks {
using namespace cpa::profile;

bool GameHookInstaller::InstallArrestedRacerMinimapHook() {
    if (m_hooks.m_bArrestedRacerMinimapInstalled) return true;
    // Only the racer marker list's IsActive call is redirected. Native
    // code skips this vehicle, packs remaining markers, then hides unused slots.
    constexpr std::uint8_t expected[] = {0xFF, 0x92, 0x88, 0, 0, 0};
    std::uint8_t replacement[] = {cpa::x86::CallRelative, 0, 0, 0, 0, cpa::x86::Nop};
    constexpr auto address = game::address::callsite::MinimapRacerIsActive;
    const auto displacement = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(m_callbacks.HookMinimapRacerIsActive) -
        static_cast<std::intptr_t>(GameMemory::Rebase(address) + cpa::x86::RelativeBranchSize));
    std::memcpy(replacement + 1, &displacement, sizeof(displacement));
    if (!cpa::CodePatcher::Patch(address, expected, replacement,
            sizeof(expected), false)) {
        DebugWrite("minimap racer filter signature mismatch; arrest and visibility filters disabled");
        return false;
    }
    m_hooks.m_bArrestedRacerMinimapInstalled = true;
    DebugWrite("native minimap racer arrest and direct visibility filters installed");
    return true;
}

bool GameHookInstaller::InstallPoliceMinimapVisibilityHook() {
    if (m_hooks.m_bPoliceMinimapVisibilityInstalled) return true;
    constexpr std::uint8_t gate[] = {0x8A, 0x0D, 0x00, 0xCF, 0x91, 0x00};
    const auto* gateAddress = reinterpret_cast<const void*>(GameMemory::Rebase(game::address::function::MinimapPoliceVisibilityGate));
    if (!GameMemory::IsReadable(gateAddress, sizeof(gate)) ||
        std::memcmp(gateAddress, gate, sizeof(gate)) != 0) {
        DebugWrite("police minimap visibility signature mismatch; override disabled");
        return false;
    }
    constexpr std::uint8_t expected[] = {cpa::x86::CallRelative, 0xFE, 0xC0, 0xFD, 0xFF};
    std::uint8_t replacement[] = {cpa::x86::CallRelative, 0, 0, 0, 0};
    constexpr auto address = game::address::callsite::MinimapUpdatePolice;
    const auto displacement = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(m_callbacks.HookMinimapUpdatePolice) -
        static_cast<std::intptr_t>(GameMemory::Rebase(address) + cpa::x86::RelativeBranchSize));
    std::memcpy(replacement + 1, &displacement, sizeof(displacement));
    if (!cpa::CodePatcher::Patch(address, expected, replacement,
            sizeof(expected), false)) {
        DebugWrite("police minimap call signature mismatch; override disabled");
        return false;
    }
    m_hooks.m_bPoliceMinimapVisibilityInstalled = true;
    DebugWrite("police minimap markers enabled for patrol and pursuit");
    return true;
}

bool GameHookInstaller::InstallHudTickHook() {
    auto** slot = reinterpret_cast<void**>(
        GameMemory::Rebase(game::address::vtable::HudWidgetArray) + sizeof(void*));
    if (!GameMemory::IsReadable(slot)) {
        DebugWrite("unsupported speed.exe: HUD tick vtable mismatch");
        return false;
    }
    if (*slot != reinterpret_cast<void*>(
                     GameMemory::Rebase(game::address::function::HudWidgetArrayTick))) {
        if (GameMemory::IsExternalExecutableAddress(*slot)) {
            DebugWrite("HUD tick already hooked; keeping the active controller");
            return true;
        }
        DebugWrite("unsupported speed.exe: HUD tick vtable mismatch");
        return false;
    }
    DWORD oldProtect = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtect)) {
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

bool GameHookInstaller::InstallFEPackageStartupHook() {
    if (m_hooks.m_bFEPackageStartupInstalled) {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::function::
                FEPackageStartup));
    constexpr std::size_t stolenSize =
        sizeof(kExpectedFEPackageStartupPrologue);
    if (!GameMemory::IsReadable(target, stolenSize) ||
        std::memcmp(
            target,
            kExpectedFEPackageStartupPrologue,
            stolenSize) != 0) {
        DebugWrite(
            "FEPackage Startup signature mismatch; frontend extensions disabled");
        return false;
    }

    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + cpa::x86::RelativeBranchSize,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = cpa::x86::JumpRelative;
    const std::int32_t jumpBack =
        static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                target + stolenSize) -
            reinterpret_cast<std::intptr_t>(
                trampoline + stolenSize + cpa::x86::RelativeBranchSize));
    std::memcpy(
        trampoline + stolenSize + 1u,
        &jumpBack,
        sizeof(jumpBack));
    m_hooks.m_pFEPackageStartupTrampoline = trampoline;
    m_hooks.m_pFEPackageStartup =
        reinterpret_cast<FEPackageStartupFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target,
            stolenSize,
            PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        m_hooks.m_pFEPackageStartup = nullptr;
        m_hooks.m_pFEPackageStartupTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = cpa::x86::JumpRelative;
    const std::int32_t jumpToHook =
        static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                m_callbacks.HookFEPackageStartup) -
            reinterpret_cast<std::intptr_t>(
                target + cpa::x86::RelativeBranchSize));
    std::memcpy(
        target + 1u,
        &jumpToHook,
        sizeof(jumpToHook));
    for (std::size_t index = cpa::x86::RelativeBranchSize;
         index < stolenSize;
         ++index) {
        target[index] = cpa::x86::Nop;
    }
    DWORD ignored = 0;
    VirtualProtect(
        target,
        stolenSize,
        oldProtect,
        &ignored);
    FlushInstructionCache(
        GetCurrentProcess(),
        target,
        stolenSize);

    m_hooks.m_bFEPackageStartupInstalled = true;
    DebugWrite(
        "frontend package Startup hook installed");
    return true;
}

bool GameHookInstaller::InstallCarSelectRefreshHook() {
    if (m_hooks.m_bCarSelectRefreshInstalled) {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::function::
                CarSelectRefresh));
    constexpr std::size_t stolenSize =
        sizeof(kExpectedCarSelectRefreshPrologue);
    if (!GameMemory::IsReadable(target, stolenSize) ||
        std::memcmp(
            target,
            kExpectedCarSelectRefreshPrologue,
            stolenSize) != 0) {
        DebugWrite(
            "Car Select refresh signature mismatch; Police Motor Pool presentation disabled");
        return false;
    }

    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + cpa::x86::RelativeBranchSize,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = cpa::x86::JumpRelative;
    const std::int32_t jumpBack =
        static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                target + stolenSize) -
            reinterpret_cast<std::intptr_t>(
                trampoline + stolenSize + cpa::x86::RelativeBranchSize));
    std::memcpy(
        trampoline + stolenSize + 1u,
        &jumpBack,
        sizeof(jumpBack));
    m_hooks.m_pCarSelectRefreshTrampoline = trampoline;
    m_hooks.m_pCarSelectRefresh =
        reinterpret_cast<CarSelectRefreshFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target,
            stolenSize,
            PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        m_hooks.m_pCarSelectRefresh = nullptr;
        m_hooks.m_pCarSelectRefreshTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = cpa::x86::JumpRelative;
    const std::int32_t jumpToHook =
        static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                m_callbacks.HookCarSelectRefresh) -
            reinterpret_cast<std::intptr_t>(
                target + cpa::x86::RelativeBranchSize));
    std::memcpy(
        target + 1u,
        &jumpToHook,
        sizeof(jumpToHook));
    for (std::size_t index = cpa::x86::RelativeBranchSize;
         index < stolenSize;
         ++index) {
        target[index] = cpa::x86::Nop;
    }
    DWORD ignored = 0;
    VirtualProtect(
        target,
        stolenSize,
        oldProtect,
        &ignored);
    FlushInstructionCache(
        GetCurrentProcess(),
        target,
        stolenSize);

    m_hooks.m_bCarSelectRefreshInstalled = true;
    DebugWrite(
        "Police Motor Pool Car Select refresh hook installed");
    return true;
}

bool GameHookInstaller::InstallCarSelectNotifyHook() {
    if (m_hooks.m_bCarSelectNotifyInstalled) {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::function::
                CarSelectNotify));
    constexpr std::size_t stolenSize =
        sizeof(kExpectedCarSelectNotifyPrologue);
    if (!GameMemory::IsReadable(target, stolenSize) ||
        std::memcmp(
            target,
            kExpectedCarSelectNotifyPrologue,
            stolenSize) != 0) {
        DebugWrite(
            "Car Select Notify signature mismatch; Police Motor Pool Sell guard disabled");
        return false;
    }

    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + cpa::x86::RelativeBranchSize,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = cpa::x86::JumpRelative;
    const std::int32_t jumpBack =
        static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                target + stolenSize) -
            reinterpret_cast<std::intptr_t>(
                trampoline + stolenSize + cpa::x86::RelativeBranchSize));
    std::memcpy(
        trampoline + stolenSize + 1u,
        &jumpBack,
        sizeof(jumpBack));
    m_hooks.m_pCarSelectNotifyTrampoline = trampoline;
    m_hooks.m_pCarSelectNotify =
        reinterpret_cast<CarSelectNotifyFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target,
            stolenSize,
            PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        m_hooks.m_pCarSelectNotify = nullptr;
        m_hooks.m_pCarSelectNotifyTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = cpa::x86::JumpRelative;
    const std::int32_t jumpToHook =
        static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                m_callbacks.HookCarSelectNotify) -
            reinterpret_cast<std::intptr_t>(
                target + cpa::x86::RelativeBranchSize));
    std::memcpy(
        target + 1u,
        &jumpToHook,
        sizeof(jumpToHook));
    DWORD ignored = 0;
    VirtualProtect(
        target,
        stolenSize,
        oldProtect,
        &ignored);
    FlushInstructionCache(
        GetCurrentProcess(),
        target,
        stolenSize);

    m_hooks.m_bCarSelectNotifyInstalled = true;
    DebugWrite(
        "Police Motor Pool Car Select Sell guard installed");
    return true;
}

bool GameHookInstaller::InstallHudPackageLoadHook() {
    if (m_hooks.m_bHudPackageLoadInstalled) {
        return true;
    }
    auto* call =
        reinterpret_cast<std::uint8_t*>(
            GameMemory::Rebase(
                game::address::callsite::
                    HudPackageLoad));
    if (!GameMemory::IsReadable(
            call,
            sizeof(kExpectedHudPackageLoadCall)) ||
        std::memcmp(
            call,
            kExpectedHudPackageLoadCall,
            sizeof(kExpectedHudPackageLoadCall)) != 0) {
        DebugWrite(
            "HUD package-load callsite mismatch; "
            "custom police panel disabled");
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            call,
            sizeof(kExpectedHudPackageLoadCall),
            PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        return false;
    }
    call[0] = cpa::x86::CallRelative;
    const std::int32_t displacement =
        static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                m_callbacks.HookHudPackageLoad) -
            reinterpret_cast<std::intptr_t>(
                call + cpa::x86::RelativeBranchSize));
    std::memcpy(
        call + 1,
        &displacement,
        sizeof(displacement));
    DWORD ignored = 0;
    VirtualProtect(
        call,
        sizeof(kExpectedHudPackageLoadCall),
        oldProtect,
        &ignored);
    FlushInstructionCache(
        GetCurrentProcess(),
        call,
        sizeof(kExpectedHudPackageLoadCall));
    m_hooks.m_bHudPackageLoadInstalled = true;
    DebugWrite(
        "HUD package sibling-load hook installed at speed.exe+0x1A6754");
    return true;
}

bool GameHookInstaller::InstallMinimapTickHook() {
    if (m_hooks.m_bMinimapInstalled) return true;
    auto** slot = reinterpret_cast<void**>(
        GameMemory::Rebase(game::address::vtable::HudMinimap) +
        sizeof(void*));
    if (!GameMemory::IsReadable(slot) ||
        *slot != reinterpret_cast<void*>(
            GameMemory::Rebase(
                game::address::function::
                    HudMinimapTick))) {
        DebugWrite(
            "unsupported speed.exe: minimap tick vtable mismatch");
        return false;
    }
    DWORD oldProtect = 0;
    if (!VirtualProtect(
            slot, sizeof(void*), PAGE_READWRITE,
            &oldProtect)) {
        return false;
    }
    m_hooks.m_pMinimapTick =
        reinterpret_cast<MinimapTickFn>(*slot);
    *slot = reinterpret_cast<void*>(m_callbacks.HookMinimapTick);
    DWORD ignored = 0;
    VirtualProtect(
        slot, sizeof(void*), oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), slot, sizeof(void*));
    m_hooks.m_bMinimapInstalled = true;
    DebugWrite(
        "police-player patrol minimap hook installed");
    return true;
}

}  // namespace cpa::hooks
