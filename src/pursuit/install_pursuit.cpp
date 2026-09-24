#include "platform/mw05/pursuit_hooks.hpp"
#include "platform/x86.hpp"
#include "game/game_hook_installer.hpp"

#include <cstring>

#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/executable_profile.hpp"
#include "pursuit/perpetrator.hpp"
#include "platform/calling_conventions.hpp"
#include <array>

namespace cpa::hooks
{
using namespace cpa::profile;

namespace
{
native::Attrib::Gen::pursuitlevels* CPA_FASTCALL HelicopterTargetLevelProfile(
    nfs::IPerpetratorView::NativeType* perpetrator,
    void*
)
{
    // A helicopter may observe a police/civilian object or a detached target.
    // A live helicopter pursuit does not imply that this object has IPerpetrator.
    return nfs::IPerpetratorView(perpetrator).GetLevelProfile();
}
}

bool GameHookInstaller::InstallHelicopterPerpetratorGuard()
{
    static bool installed = false;
    if (installed)
    {
        return true;
    }
    constexpr auto address = game::address::callsite::HelicopterTargetLevelProfile;
    // mov eax,[esi]; mov ecx,esi; call [eax+10h]. Replace all three whole
    // instructions with mov ecx,esi; call fastcall(perp, unused). Both calls
    // have no stack arguments and return the profile in EAX. The existing
    // null-result branch at 41713E selects the native 250-unit default range.

    if (!GameMemory::MatchesCode(
        address + sizeof(game::mw05::PursuitHooks::HelicopterTargetLevelProfileSignature),
        game::mw05::PursuitHooks::HelicopterTargetLevelContinuationSignature
    ))
    {
        DebugWrite("helicopter visibility guard: unsupported native continuation");
        return false;
    }
    std::array<std::uint8_t, sizeof(game::mw05::PursuitHooks::HelicopterTargetLevelProfileSignature)> replacement{
        0x8B,
        0xCE,
        0xE8
    };
    const auto displacement = static_cast<std::int32_t>(
        reinterpret_cast<std::uintptr_t>(&HelicopterTargetLevelProfile) - GameMemory::Rebase(address) - replacement.
        size());
    std::memcpy(replacement.data() + 3, &displacement, sizeof(displacement));
    installed = CodePatcher::Patch(
        address,
        game::mw05::PursuitHooks::HelicopterTargetLevelProfileSignature,
        replacement.data(),
        replacement.size(),
        false
    );
    DebugWrite(
        installed
            ? "helicopter visibility guard installed: absent perpetrator uses native default range"
            : "helicopter visibility guard installation failed"
    );
    return installed;
}

bool GameHookInstaller::InstallHelicopterPursuitProfileGuard()
{
    static bool installed = false;
    if (installed)
    {
        return true;
    }
    constexpr auto address = game::address::callsite::HelicopterPursuitLevelProfile;
    // 412F6A resolves IPerpetrator, but the native call dereferences even a
    // null result (also explicitly produced at 412F71). The police player
    // has no perpetrator. Preserve the existing null-profile exit at 412F7C.
    // mov edx,[eax]; mov ecx,eax; call [edx+10h] -> mov ecx,eax; call guard.

    if (!GameMemory::MatchesCode(
        address + sizeof(game::mw05::PursuitHooks::HelicopterPursuitLevelProfileSignature),
        game::mw05::PursuitHooks::HelicopterPursuitLevelContinuationSignature
    ))
    {
        DebugWrite("helicopter pursuit profile guard: unsupported native continuation");
        return false;
    }
    std::array<std::uint8_t, sizeof(game::mw05::PursuitHooks::HelicopterPursuitLevelProfileSignature)> replacement{
        0x8B,
        0xC8,
        0xE8
    };
    const auto displacement = static_cast<std::int32_t>(
        reinterpret_cast<std::uintptr_t>(&HelicopterTargetLevelProfile) - GameMemory::Rebase(address) - replacement.
        size());
    std::memcpy(replacement.data() + 3, &displacement, sizeof(displacement));
    installed = CodePatcher::Patch(
        address,
        game::mw05::PursuitHooks::HelicopterPursuitLevelProfileSignature,
        replacement.data(),
        replacement.size(),
        false
    );
    DebugWrite(
        installed
            ? "helicopter pursuit profile guard installed: absent perpetrator uses native skip"
            : "helicopter pursuit profile guard installation failed"
    );
    return installed;
}

bool GameHookInstaller::InstallScriptSpawnCopDetour()
{
    if (m_hooks.m_bScriptSpawnCopInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::ScriptSpawnCop));
    if (!GameMemory::MatchesBytes(target, kExpectedScriptSpawnCopPrologue))
    {
        DebugWrite("script SpawnCop signature mismatch; spawn-origin redirect disabled");
        return false;
    }

    constexpr std::size_t stolenSize = sizeof(kExpectedScriptSpawnCopPrologue);
    if (!CodePatcher::InstallDetour(
        target,
        stolenSize,
        m_callbacks.HookScriptSpawnCop,
        m_hooks.m_pScriptSpawnCop,
        m_hooks.m_pScriptSpawnCopTrampoline
    ))
    {
        return false;
    }

    m_hooks.m_bScriptSpawnCopInstalled = true;
    DebugWrite("script SpawnCop origin redirected to focused AI racer");
    return true;
}

bool GameHookInstaller::InstallSetCopGoalDetour()
{
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::SetAiCopPursuitGoal));
    if (!GameMemory::MatchesBytes(target, kExpectedSetCopGoalPrologue))
    {
        DebugWrite("SetAICopPursuitGoal signature mismatch; fallback disabled");
        return false;
    }
    constexpr std::size_t stolenSize = sizeof(kExpectedSetCopGoalPrologue);
    if (!CodePatcher::InstallDetour(
        target,
        stolenSize,
        m_callbacks.HookSetCopGoal,
        m_hooks.m_pSetCopGoal,
        m_hooks.m_pSetCopGoalTrampoline
    ))
    {
        return false;
    }
    DebugWrite("cop-goal fallback hook installed");
    return true;
}

bool GameHookInstaller::InstallFindInterfaceHook()
{
    if (m_hooks.m_bFindInterfaceInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::FindInterface));
    constexpr std::size_t stolenSize = sizeof(kExpectedFindInterfacePrologue);
    if (!GameMemory::MatchesBytes(target, kExpectedFindInterfacePrologue, stolenSize))
    {
        DebugWrite("FindInterface signature mismatch; player IPursuitAI disabled");
        return false;
    }
    if (!m_callbacks.PrepareInterfaces())
    {
        return false;
    }
    if (!CodePatcher::InstallDetour(
        target,
        stolenSize,
        m_callbacks.HookFindInterface,
        m_hooks.m_pFindInterface,
        m_hooks.m_pFindInterfaceTrampoline
    ))
    {
        return false;
    }

    m_hooks.m_bFindInterfaceInstalled = true;
    DebugWrite("player vehicle police-role interface adapters installed");
    return true;
}

bool GameHookInstaller::InstallCopManagerAddVehicleHook()
{
    if (m_hooks.m_bCopManagerAddVehicleInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::callsite::CopManagerAddVehicle));
    constexpr std::size_t patchedSize = sizeof(kExpectedCopManagerAddVehicleCallsite);
    if (!GameMemory::IsReadable(target, kCopManagerTaskAddContinuation) || std::memcmp(
            target,
            kExpectedCopManagerAddVehicleCallsite,
            patchedSize
        ) != 0 || std::memcmp(
            target + kCopManagerTaskAddCallOffset,
            kExpectedCopManagerTaskAddCall,
            sizeof(kExpectedCopManagerTaskAddCall)
        ) != 0)
    {
        DebugWrite("AICopManager pursuit creation mismatch; " "AICopManager AddVehicle synchronization disabled");
        return false;
    }

    auto* stub = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr,
        kCopManagerTaskAddStubAllocationSize,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE
    ));
    if (!stub)
    {
        return false;
    }

    // Reproduce the complete native task+0x78 add call, then synchronize the
    // PlayerCar adapter. ESI is the newly created pursuit task and the broker
    // keeps the request IVehicle alive until AICopManager::Update returns.

    std::memcpy(
        stub,
        game::mw05::PursuitHooks::CopManagerCreatePursuitStub,
        sizeof(game::mw05::PursuitHooks::CopManagerCreatePursuitStub)
    );
    const auto helper = reinterpret_cast<std::uintptr_t>(m_callbacks.RegisterPolicePlayerWithNewPursuitTask);
    std::memcpy(stub + kCopManagerTaskAddHelperOffset, &helper, sizeof(helper));
    CodePatcher::WriteRelativeJump(stub + kCopManagerTaskAddJumpOffset, target + kCopManagerTaskAddContinuation);
    FlushInstructionCache(GetCurrentProcess(), stub, sizeof(game::mw05::PursuitHooks::CopManagerCreatePursuitStub));

    DWORD oldProtect = 0;
    if (!VirtualProtect(target, patchedSize, PAGE_EXECUTE_READWRITE, &oldProtect))
    {
        VirtualFree(stub, 0, MEM_RELEASE);
        return false;
    }
    CodePatcher::WriteRelativeJump(target, stub);
    DWORD ignored = 0;
    VirtualProtect(target, patchedSize, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), target, patchedSize);

    m_hooks.m_pCopManagerAddVehicleStub = stub;
    m_hooks.m_bCopManagerAddVehicleInstalled = true;
    DebugWrite("AICopManager AddVehicle callsite synchronization installed");
    return true;
}

bool GameHookInstaller::InstallCopManagerUpdateHook()
{
    if (!InstallHelicopterPerpetratorGuard() || !InstallHelicopterPursuitProfileGuard())
    {
        return false;
    }
    if (!InstallPursuitContingentPolicy())
    {
        return false;
    }
    // Diagnostics are optional; failure must not disable the native fix.
    InstallReinforcementObservation();
    if (m_hooks.m_bCopManagerUpdateInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::UpdateCopManager));
    constexpr std::size_t stolenSize = sizeof(kExpectedCopManagerUpdatePrologue);
    if (!GameMemory::MatchesBytes(target, kExpectedCopManagerUpdatePrologue, stolenSize))
    {
        DebugWrite("AICopManager update signature mismatch; " "late pursuit broker disabled");
        return false;
    }

    if (!CodePatcher::InstallDetour(
        target,
        stolenSize,
        m_callbacks.HookCopManagerUpdate,
        m_hooks.m_pCopManagerUpdate,
        m_hooks.m_pCopManagerUpdateTrampoline
    ))
    {
        return false;
    }

    m_hooks.m_bCopManagerUpdateInstalled = true;
    DebugWrite("late AICopManager pursuit-request broker installed");
    return true;
}

bool GameHookInstaller::InstallPursuitContingentPolicy()
{
    if (m_hooks.m_bPursuitContingentPolicyInstalled)
    {
        return true;
    }
    if (!m_callbacks.HookContingentProfile || !m_callbacks.HookContingentUsesHeatBudget)
    {
        return false;
    }
    std::uint8_t replacement[sizeof(kExpectedPursuitContingentPolicy)];
    std::memcpy(replacement, kExpectedPursuitContingentPolicy, sizeof(replacement));
    const auto base = GameMemory::Rebase(game::address::callsite::PursuitContingentPolicy);
    const auto redirectCall = [&](std::size_t offset, const void* destination)
    {
        replacement[offset] = 0xE8;
        const auto displacement = static_cast<std::int32_t>(
            reinterpret_cast<std::uintptr_t>(destination) - (base + offset + x86::RelativeBranchSize));
        std::memcpy(replacement + offset + 1, &displacement, sizeof(displacement));
    };
    redirectCall(kContingentProfileCallOffset, reinterpret_cast<const void*>(m_callbacks.HookContingentProfile));
    redirectCall(kContingentLimitCallOffset, reinterpret_cast<const void*>(m_callbacks.HookContingentUsesHeatBudget));
    replacement[kContingentLimitCallOffset + x86::RelativeBranchSize] = x86::Nop;
    // Install both calls together, before the gameplay hooks become active.
    // No relative instruction is relocated and no global classification is patched.
    if (!CodePatcher::Patch(
        game::address::callsite::PursuitContingentPolicy,
        kExpectedPursuitContingentPolicy,
        replacement,
        sizeof(replacement),
        false
    ))
    {
        DebugWrite("pursuit contingent signature mismatch; native reinforcement policy unavailable");
        return false;
    }
    m_hooks.m_bPursuitContingentPolicyInstalled = true;
    DebugWrite("native reinforcement contingent uses each AI target's Heat profile in police mode");
    return true;
}

bool GameHookInstaller::InstallReinforcementObservation()
{
    auto* request = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::PursuitCopRequest));
    auto* placement = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::PlacePursuitCop));
    if (!m_hooks.m_pPursuitCopRequest && (!m_callbacks.HookPursuitCopRequest || !
                                          GameMemory::MatchesBytes(request, kExpectedPursuitCopRequest) || !
                                          CodePatcher::InstallDetour(
                                              request,
                                              sizeof(kExpectedPursuitCopRequest),
                                              m_callbacks.HookPursuitCopRequest,
                                              m_hooks.m_pPursuitCopRequest,
                                              m_hooks.m_pPursuitCopRequestTrampoline
                                          )))
    {
        DebugWrite("native CopRequest observation unavailable");
        return false;
    }
    if (!m_hooks.m_pPlacePursuitCop && (!m_callbacks.HookPlacePursuitCop || !
                                        GameMemory::MatchesBytes(placement, kExpectedPlacePursuitCop) || !
                                        CodePatcher::InstallDetour(
                                            placement,
                                            sizeof(kExpectedPlacePursuitCop),
                                            m_callbacks.HookPlacePursuitCop,
                                            m_hooks.m_pPlacePursuitCop,
                                            m_hooks.m_pPlacePursuitCopTrampoline
                                        )))
    {
        DebugWrite("native cop placement observation unavailable");
        return false;
    }
    return true;
}

bool GameHookInstaller::InstallPursuitSupportRequestHook()
{
    if (m_hooks.m_bPursuitSupportRequestInstalled)
    {
        return true;
    }
    auto** slot = reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::PursuitInterface) +
                                           game::slot::PursuitSupportRequest * sizeof(void*));
    void* expected = reinterpret_cast<void*>(GameMemory::Rebase(game::address::function::GetPursuitSupportRequest));
    if (!GameMemory::IsReadable(slot) || *slot != expected || !GameMemory::IsReadable(
            expected,
            sizeof(kExpectedPursuitSupportRequestPrologue)
        ) || std::memcmp(
            expected,
            kExpectedPursuitSupportRequestPrologue,
            sizeof(kExpectedPursuitSupportRequestPrologue)
        ) != 0)
    {
        DebugWrite("IPursuit support-request signature mismatch; " "native police reinforcement bridge disabled");
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtect))
    {
        return false;
    }
    m_hooks.m_pPursuitSupportRequest = reinterpret_cast<PursuitSupportRequestFn>(*slot);
    *slot = reinterpret_cast<void*>(m_callbacks.HookPursuitSupportRequest);
    DWORD ignored = 0;
    VirtualProtect(slot, sizeof(void*), oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
    m_hooks.m_bPursuitSupportRequestInstalled = true;
    DebugWrite("native IPursuit reinforcement-request bridge installed");
    return true;
}
} // namespace cpa::hooks
