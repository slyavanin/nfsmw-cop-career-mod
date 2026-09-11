#include "core/x86.hpp"
#include "hooks/game_hook_installer.hpp"

#include <cstring>

#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/executable_profile.hpp"

namespace cpa::hooks {
using namespace cpa::profile;

bool GameHookInstaller::InstallScriptSpawnCopDetour() {
    if (m_hooks.m_bScriptSpawnCopInstalled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(game::address::function::ScriptSpawnCop));
    if (!GameMemory::IsReadable(target, sizeof(kExpectedScriptSpawnCopPrologue)) ||
        std::memcmp(
            target, kExpectedScriptSpawnCopPrologue,
            sizeof(kExpectedScriptSpawnCopPrologue)) != 0) {
        DebugWrite(
            "script SpawnCop signature mismatch; spawn-origin redirect disabled");
        return false;
    }

    constexpr std::size_t stolenSize =
        sizeof(kExpectedScriptSpawnCopPrologue);
    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + cpa::x86::RelativeBranchSize, MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = cpa::x86::JumpRelative;
    const std::int32_t jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(
            trampoline + stolenSize + cpa::x86::RelativeBranchSize));
    std::memcpy(
        trampoline + stolenSize + 1, &jumpBack,
        sizeof(jumpBack));
    m_hooks.m_pScriptSpawnCopTrampoline = trampoline;
    m_hooks.m_pScriptSpawnCop =
        reinterpret_cast<ScriptSpawnCopFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize, PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        m_hooks.m_pScriptSpawnCop = nullptr;
        m_hooks.m_pScriptSpawnCopTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = cpa::x86::JumpRelative;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(m_callbacks.HookScriptSpawnCop) -
        reinterpret_cast<std::intptr_t>(target + cpa::x86::RelativeBranchSize));
    std::memcpy(target + 1, &jumpToHook, sizeof(jumpToHook));
    for (std::size_t i = cpa::x86::RelativeBranchSize; i < stolenSize; ++i) {
        target[i] = cpa::x86::Nop;
    }
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), target, stolenSize);

    m_hooks.m_bScriptSpawnCopInstalled = true;
    DebugWrite(
        "script SpawnCop origin redirected to focused AI racer");
    return true;
}

bool GameHookInstaller::InstallSetCopGoalDetour() {
    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(game::address::function::SetAiCopPursuitGoal));
    if (!GameMemory::IsReadable(target, sizeof(kExpectedSetCopGoalPrologue)) ||
        std::memcmp(target, kExpectedSetCopGoalPrologue,
                    sizeof(kExpectedSetCopGoalPrologue)) != 0) {
        DebugWrite("SetAICopPursuitGoal signature mismatch; fallback disabled");
        return false;
    }
    constexpr std::size_t stolenSize = sizeof(kExpectedSetCopGoalPrologue);
    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + cpa::x86::RelativeBranchSize, MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = cpa::x86::JumpRelative;
    const std::int32_t jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(trampoline + stolenSize + cpa::x86::RelativeBranchSize));
    std::memcpy(trampoline + stolenSize + 1, &jumpBack, sizeof(jumpBack));

    DWORD oldProtect = 0;
    if (!VirtualProtect(target, stolenSize, PAGE_EXECUTE_READWRITE,
                        &oldProtect)) {
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = cpa::x86::JumpRelative;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(m_callbacks.HookSetCopGoal) -
        reinterpret_cast<std::intptr_t>(target + cpa::x86::RelativeBranchSize));
    std::memcpy(target + 1, &jumpToHook, sizeof(jumpToHook));
    for (std::size_t i = cpa::x86::RelativeBranchSize; i < stolenSize; ++i) target[i] = cpa::x86::Nop;
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), target, stolenSize);
    m_hooks.m_pSetCopGoalTrampoline = trampoline;
    m_hooks.m_pSetCopGoal = reinterpret_cast<SetCopGoalFn>(trampoline);
    DebugWrite("cop-goal fallback hook installed");
    return true;
}

bool GameHookInstaller::InstallFindInterfaceHook() {
    if (m_hooks.m_bFindInterfaceInstalled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::function::FindInterface));
    constexpr std::size_t stolenSize =
        sizeof(kExpectedFindInterfacePrologue);
    if (!GameMemory::IsReadable(target, stolenSize) ||
        std::memcmp(
            target, kExpectedFindInterfacePrologue,
            stolenSize) != 0) {
        DebugWrite(
            "FindInterface signature mismatch; player IPursuitAI disabled");
        return false;
    }
    if (!m_callbacks.PrepareInterfaces()) return false;
    auto* trampoline =
        static_cast<std::uint8_t*>(VirtualAlloc(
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
        trampoline + stolenSize + 1,
        &jumpBack, sizeof(jumpBack));
    m_hooks.m_pFindInterfaceTrampoline = trampoline;
    m_hooks.m_pFindInterface =
        reinterpret_cast<FindInterfaceFn>(
            trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize,
            PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        m_hooks.m_pFindInterface = nullptr;
        m_hooks.m_pFindInterfaceTrampoline = nullptr;
        VirtualFree(
            trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = cpa::x86::JumpRelative;
    const std::int32_t jumpToHook =
        static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(
                m_callbacks.HookFindInterface) -
            reinterpret_cast<std::intptr_t>(
                target + cpa::x86::RelativeBranchSize));
    std::memcpy(
        target + 1, &jumpToHook,
        sizeof(jumpToHook));
    for (std::size_t i = cpa::x86::RelativeBranchSize;
         i < stolenSize; ++i) {
        target[i] = cpa::x86::Nop;
    }
    DWORD ignored = 0;
    VirtualProtect(
        target, stolenSize, oldProtect,
        &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), target,
        stolenSize);

    m_hooks.m_bFindInterfaceInstalled = true;
    DebugWrite(
        "player vehicle police-role interface adapters installed");
    return true;
}

bool GameHookInstaller::InstallCopManagerAddVehicleHook() {
    if (m_hooks.m_bCopManagerAddVehicleInstalled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(
            game::address::callsite::
                CopManagerAddVehicle));
    constexpr std::size_t patchedSize =
        sizeof(kExpectedCopManagerAddVehicleCallsite);
    if (!GameMemory::IsReadable(target, kCopManagerTaskAddContinuation) ||
        std::memcmp(
            target,
            kExpectedCopManagerAddVehicleCallsite,
            patchedSize) != 0 ||
        std::memcmp(target + kCopManagerTaskAddCallOffset,
            kExpectedCopManagerTaskAddCall,
            sizeof(kExpectedCopManagerTaskAddCall)) != 0) {
        DebugWrite(
            "AICopManager pursuit creation mismatch; "
            "AICopManager AddVehicle synchronization disabled");
        return false;
    }

    auto* stub = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, kCopManagerTaskAddStubAllocationSize, MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!stub) return false;

    // Reproduce the complete native task+0x78 add call, then synchronize the
    // PlayerCar adapter. ESI is the newly created pursuit task and the broker
    // keeps the request IVehicle alive until AICopManager::Update returns.
    constexpr std::uint8_t stubTemplate[] = {
        0x8B, 0x06,
        0x51,
        0x8B, 0xCE,
        0xFF, 0x50, 0x78,
        0x0F, 0xB6, 0xC0,
        0x50,
        0x60,
        0x8B, 0x44, 0x24, 0x20,
        0x50,
        0x56,
        0xB8, 0, 0, 0, 0,
        0xFF, 0xD0,
        0x83, 0xC4, 0x08,
        0x61,
        0x58,
        0xE9, 0, 0, 0, 0
    };
    std::memcpy(
        stub, stubTemplate, sizeof(stubTemplate));
    const auto helper = reinterpret_cast<std::uintptr_t>(
        m_callbacks.RegisterPolicePlayerWithNewPursuitTask);
    std::memcpy(
        stub + kCopManagerTaskAddHelperOffset, &helper, sizeof(helper));
    CodePatcher::WriteRelativeJump(stub + kCopManagerTaskAddJumpOffset, target + kCopManagerTaskAddContinuation);
    FlushInstructionCache(
        GetCurrentProcess(), stub,
        sizeof(stubTemplate));

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, patchedSize, PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        VirtualFree(stub, 0, MEM_RELEASE);
        return false;
    }
    CodePatcher::WriteRelativeJump(target, stub);
    DWORD ignored = 0;
    VirtualProtect(
        target, patchedSize, oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), target, patchedSize);

    m_hooks.m_pCopManagerAddVehicleStub = stub;
    m_hooks.m_bCopManagerAddVehicleInstalled = true;
    DebugWrite(
        "AICopManager AddVehicle callsite synchronization installed");
    return true;
}

bool GameHookInstaller::InstallCopManagerUpdateHook() {
    if (m_hooks.m_bCopManagerUpdateInstalled) return true;
    auto* target = reinterpret_cast<std::uint8_t*>(
        GameMemory::Rebase(game::address::function::UpdateCopManager));
    constexpr std::size_t stolenSize =
        sizeof(kExpectedCopManagerUpdatePrologue);
    if (!GameMemory::IsReadable(target, stolenSize) ||
        std::memcmp(
            target, kExpectedCopManagerUpdatePrologue,
            stolenSize) != 0) {
        DebugWrite(
            "AICopManager update signature mismatch; "
            "late pursuit broker disabled");
        return false;
    }

    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, stolenSize + cpa::x86::RelativeBranchSize, MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE));
    if (!trampoline) return false;
    std::memcpy(trampoline, target, stolenSize);
    trampoline[stolenSize] = cpa::x86::JumpRelative;
    const std::int32_t jumpBack = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(target + stolenSize) -
        reinterpret_cast<std::intptr_t>(
            trampoline + stolenSize + cpa::x86::RelativeBranchSize));
    std::memcpy(
        trampoline + stolenSize + 1, &jumpBack,
        sizeof(jumpBack));
    m_hooks.m_pCopManagerUpdateTrampoline = trampoline;
    m_hooks.m_pCopManagerUpdate =
        reinterpret_cast<CopManagerUpdateFn>(trampoline);

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            target, stolenSize, PAGE_EXECUTE_READWRITE,
            &oldProtect)) {
        m_hooks.m_pCopManagerUpdate = nullptr;
        m_hooks.m_pCopManagerUpdateTrampoline = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    target[0] = cpa::x86::JumpRelative;
    const std::int32_t jumpToHook = static_cast<std::int32_t>(
        reinterpret_cast<std::intptr_t>(m_callbacks.HookCopManagerUpdate) -
        reinterpret_cast<std::intptr_t>(target + cpa::x86::RelativeBranchSize));
    std::memcpy(
        target + 1, &jumpToHook, sizeof(jumpToHook));
    for (std::size_t i = cpa::x86::RelativeBranchSize; i < stolenSize; ++i) {
        target[i] = cpa::x86::Nop;
    }
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), target, stolenSize);

    m_hooks.m_bCopManagerUpdateInstalled = true;
    DebugWrite(
        "late AICopManager pursuit-request broker installed");
    return true;
}

bool GameHookInstaller::InstallPursuitSupportRequestHook() {
    if (m_hooks.m_bPursuitSupportRequestInstalled) {
        return true;
    }
    auto** slot = reinterpret_cast<void**>(
        GameMemory::Rebase(game::address::vtable::PursuitInterface) +
        game::slot::PursuitSupportRequest * sizeof(void*));
    void* expected = reinterpret_cast<void*>(
        GameMemory::Rebase(
            game::address::function::
                GetPursuitSupportRequest));
    if (!GameMemory::IsReadable(slot) || *slot != expected ||
        !GameMemory::IsReadable(
            expected,
            sizeof(
                kExpectedPursuitSupportRequestPrologue)) ||
        std::memcmp(
            expected,
            kExpectedPursuitSupportRequestPrologue,
            sizeof(
                kExpectedPursuitSupportRequestPrologue)) != 0) {
        DebugWrite(
            "IPursuit support-request signature mismatch; "
            "native police reinforcement bridge disabled");
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(
            slot, sizeof(void*), PAGE_READWRITE,
            &oldProtect)) {
        return false;
    }
    m_hooks.m_pPursuitSupportRequest =
        reinterpret_cast<PursuitSupportRequestFn>(*slot);
    *slot = reinterpret_cast<void*>(
        m_callbacks.HookPursuitSupportRequest);
    DWORD ignored = 0;
    VirtualProtect(
        slot, sizeof(void*), oldProtect, &ignored);
    FlushInstructionCache(
        GetCurrentProcess(), slot, sizeof(void*));
    m_hooks.m_bPursuitSupportRequestInstalled = true;
    DebugWrite(
        "native IPursuit reinforcement-request bridge installed");
    return true;
}

}  // namespace cpa::hooks
