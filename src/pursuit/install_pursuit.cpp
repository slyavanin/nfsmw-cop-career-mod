#include "platform/mw05/pursuit_hooks.hpp"
#include "platform/logger.hpp"
#include "platform/x86.hpp"
#include "game/game_hook_installer.hpp"

#include <cstring>

#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/executable_profile.hpp"
#include "platform/mw05/pursuit.hpp"

namespace cpa::hooks
{
using namespace cpa::profile;

bool GameHookInstaller::InstallScriptSpawnCopDetour()
{
    if (m_hooks.m_bScriptSpawnCopInstalled)
    {
        return true;
    }
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::ScriptSpawnCop));
    if (!GameMemory::MatchesBytes(target, kExpectedScriptSpawnCopPrologue))
    {
        NFSLogWarning("script SpawnCop signature mismatch; spawn-origin redirect disabled");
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
    NFSLogDebug("script SpawnCop origin redirected to focused AI racer");
    return true;
}

bool GameHookInstaller::InstallStartCopPursuitDetour()
{
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::StartAiCopPursuit));
    if (!GameMemory::MatchesBytes(target, kExpectedStartCopPursuitPrologue))
    {
        NFSLogWarning("StartPursuit signature mismatch; fallback disabled");
        return false;
    }
    constexpr std::size_t stolenSize = sizeof(kExpectedStartCopPursuitPrologue);
    if (!CodePatcher::InstallDetour(
        target,
        stolenSize,
        m_callbacks.HookStartCopPursuit,
        m_hooks.m_pStartCopPursuit,
        m_hooks.m_pStartCopPursuitTrampoline
    ))
    {
        return false;
    }
    NFSLog("cop StartPursuit fallback hook installed");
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
        NFSLogWarning("FindInterface signature mismatch; player IPursuitAI disabled");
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
    NFSLog("player vehicle police-role interface adapters installed");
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
        NFSLogWarning("AICopManager pursuit creation mismatch; " "AICopManager AddVehicle synchronization disabled");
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
    NFSLog("AICopManager AddVehicle callsite synchronization installed");
    return true;
}

bool GameHookInstaller::InstallCopManagerUpdateHook()
{
    if (!InstallHelicopterTargetGuards())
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
        NFSLogWarning("AICopManager update signature mismatch; " "late pursuit broker disabled");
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
    NFSLog("late AICopManager pursuit-request broker installed");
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
        NFSLogWarning("pursuit contingent signature mismatch; native reinforcement policy unavailable");
        return false;
    }
    m_hooks.m_bPursuitContingentPolicyInstalled = true;
    NFSLogDebug("native reinforcement contingent uses each AI target's Heat profile in police mode");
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
        NFSLogWarning("native CopRequest observation unavailable");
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
        NFSLogWarning("native cop placement observation unavailable");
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
        NFSLogWarning("IPursuit support-request signature mismatch; " "native police reinforcement bridge disabled");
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
    NFSLog("native IPursuit reinforcement-request bridge installed");
    return true;
}

bool GameHookInstaller::InstallRoadblockPlacementHooks()
{
    if (m_hooks.m_bRoadblockPlacementInstalled) return true;
    using Layout = game::mw05::Pursuit;
    if (!m_callbacks.HookPlaceRoadblock || !m_callbacks.HookVehicleSpawningEnabled ||
        !m_callbacks.KeepRoadblockCar ||
        !GameMemory::MatchesCode(Layout::ManagerRoadblockPlacementCall, Layout::ManagerRoadblockPlacementSignature) ||
        !GameMemory::MatchesCode(Layout::ManagerPlaceRoadblock, Layout::ManagerPlaceRoadblockSignature) ||
        !GameMemory::MatchesCode(Layout::ManagerCopCleanupBranch, Layout::ManagerCopCleanupSignature) ||
        !GameMemory::MatchesCode(Layout::ManagerRemoveCop, Layout::ManagerRemoveCopSignature))
    {
        NFSLogWarning("roadblock placement signature mismatch; player roadblock equipment disabled");
        return false;
    }
    auto* gate = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(Layout::VehicleSpawningEnabled));
    auto** gateSlot = reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::CopSpawnService) +
                                              game::slot::CopManagerVehicleSpawningEnabled * sizeof(void*));
    if (!GameMemory::IsReadable(gateSlot) || *gateSlot != gate ||
        (!m_hooks.m_pVehicleSpawningEnabled &&
         !GameMemory::MatchesBytes(gate, Layout::VehicleSpawningEnabledSignature)))
    {
        NFSLogWarning("cop spawning gate signature mismatch; player roadblock equipment disabled");
        return false;
    }
    if (!m_hooks.m_pVehicleSpawningEnabled && !CodePatcher::InstallDetour(
        gate, sizeof(Layout::VehicleSpawningEnabledSignature), m_callbacks.HookVehicleSpawningEnabled,
        m_hooks.m_pVehicleSpawningEnabled, m_hooks.m_pVehicleSpawningEnabledTrampoline))
    {
        NFSLogWarning("cop spawning gate hook unavailable; player roadblock equipment disabled");
        return false;
    }
    auto* placement = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(Layout::ManagerPlaceRoadblock));
    if (!CodePatcher::InstallDetour(
        placement, sizeof(Layout::ManagerPlaceRoadblockSignature), m_callbacks.HookPlaceRoadblock,
        m_hooks.m_pPlaceRoadblock, m_hooks.m_pPlaceRoadblockTrampoline))
    {
        // The installed gate hook delegates unchanged without a placement scope.
        NFSLogWarning("roadblock placement hook unavailable; player roadblock equipment disabled");
        return false;
    }
    auto* cleanup = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(Layout::ManagerCopCleanupBranch));
    auto* stub = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr, sizeof(game::mw05::PursuitHooks::CopCleanupStub),
        MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!stub)
    {
        NFSLogWarning("cop cleanup hook allocation failed; player roadblock equipment disabled");
        return false;
    }
    using Stub = game::mw05::PursuitHooks;
    static_assert(sizeof(Stub::CopCleanupStub) ==
                  Stub::CopCleanupContinueJumpOffset + x86::RelativeBranchSize);
    std::memcpy(stub, Stub::CopCleanupStub, sizeof(Stub::CopCleanupStub));
    const auto predicate = reinterpret_cast<std::uintptr_t>(m_callbacks.KeepRoadblockCar);
    std::memcpy(stub + Stub::CopCleanupPredicateOffset, &predicate, sizeof(predicate));
    CodePatcher::WriteRelativeJump(
        stub + Stub::CopCleanupSkipJumpOffset,
        reinterpret_cast<void*>(GameMemory::Rebase(Layout::ManagerCopCleanupSkip)));
    auto* removalCall = stub + Stub::CopCleanupRemovalCallOffset;
    const auto displacement = static_cast<std::int32_t>(
        GameMemory::Rebase(Layout::ManagerRemoveCop) -
        reinterpret_cast<std::uintptr_t>(removalCall + x86::RelativeBranchSize));
    std::memcpy(removalCall + x86::RelativeDisplacementOffset, &displacement, sizeof(displacement));
    CodePatcher::WriteRelativeJump(
        stub + Stub::CopCleanupContinueJumpOffset,
        reinterpret_cast<void*>(GameMemory::Rebase(Layout::ManagerCopCleanupContinue)));
    FlushInstructionCache(GetCurrentProcess(), stub, sizeof(Stub::CopCleanupStub));
    if (!CodePatcher::RedirectJump(cleanup, stub, sizeof(Layout::ManagerCopCleanupSignature)))
    {
        VirtualFree(stub, 0, MEM_RELEASE);
        NFSLogWarning("cop cleanup hook unavailable; player roadblock equipment disabled");
        return false;
    }
    m_hooks.m_pCopCleanupStub = stub;
    m_hooks.m_bRoadblockPlacementInstalled = true;
    NFSLog("scoped native roadblock placement hooks installed");
    return true;
}
} // namespace cpa::hooks
