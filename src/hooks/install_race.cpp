#include "core/x86.hpp"
#include "hooks/game_hook_installer.hpp"

#include <cstring>

#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/executable_profile.hpp"

namespace cpa::hooks
{
using namespace cpa::profile;

bool GameHookInstaller::InstallOffRoadPerpetratorGuard()
{
    if (m_hooks.m_pOffRoadPerpetratorGuard)
    {
        return true;
    }
    constexpr auto site = game::address::callsite::OffRoadTargetInterfaces;
    auto* code = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(site));
    auto* fallback = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        game::address::callsite::OffRoadDirectionReturn
    ));
    if (!GameMemory::IsExecutableAddress(code) || !
        GameMemory::IsReadable(code, sizeof(kExpectedOffRoadTargetInterfaces)) || std::memcmp(
            code,
            kExpectedOffRoadTargetInterfaces,
            sizeof(kExpectedOffRoadTargetInterfaces)
        ) != 0 || !GameMemory::IsExecutableAddress(fallback) || !GameMemory::IsReadable(
            fallback,
            sizeof(kExpectedOffRoadDirectionReturn)
        ) || std::memcmp(fallback, kExpectedOffRoadDirectionReturn, sizeof(kExpectedOffRoadDirectionReturn)) != 0)
    {
        DebugWrite("unsupported off-road pursuit profile code; null perpetrator guard disabled");
        return false;
    }
    // Guard immediately after the target's IPerpetrator lookup. The old
    // missing-attribute fallback at 420740 still dereferenced null EBP at
    // 420AC3 and 420AFA (Wine crash, 2026-09-10). Without an offender
    // interface, return target position minus our position, skipping all
    // offender-specific prediction and road-nav updates for this tick.
    // At 420503: target position = [esp+10..18], own = [esp+68..70],
    // output pointer = [esp+A0]; EBX/EBP/ESI/EDI are saved, x87 is empty.
    constexpr std::uint8_t nullTarget[] = {
        0x8B,
        0x84,
        0x24,
        0xA0,
        0,
        0,
        0,
        // mov eax,[esp+A0]
        0xD9,
        0x44,
        0x24,
        0x10,
        // fld target.x
        0xD8,
        0x64,
        0x24,
        0x68,
        0xD9,
        0x18,
        // fsub own.x; fstp [eax]
        0xD9,
        0x44,
        0x24,
        0x14,
        // fld target.y
        0xD8,
        0x64,
        0x24,
        0x6C,
        0xD9,
        0x58,
        0x04,
        0xD9,
        0x44,
        0x24,
        0x18,
        // fld target.z
        0xD8,
        0x64,
        0x24,
        0x70,
        0xD9,
        0x58,
        0x08,
        0x5D,
        0x5B // pop ebp; pop ebx
    };
    constexpr std::size_t originalSize = sizeof(kExpectedOffRoadTargetInterfaces);
    constexpr std::size_t nullOffset = kOffRoadNullGuardSize + originalSize + x86::RelativeBranchSize;
    constexpr std::size_t stubSize = nullOffset + sizeof(nullTarget) + x86::RelativeBranchSize;
    auto* stub = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr,
        stubSize,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE
    ));
    if (!stub)
    {
        return false;
    }
    std::memcpy(stub, kOffRoadNullGuardPrefix, sizeof(kOffRoadNullGuardPrefix));
    constexpr auto toNull = static_cast<std::int32_t>(nullOffset - kOffRoadNullGuardSize);
    std::memcpy(stub + kOffRoadNullGuardDisplacement, &toNull, sizeof(toNull));
    std::memcpy(stub + kOffRoadNullGuardSize, kExpectedOffRoadTargetInterfaces, originalSize);
    CodePatcher::WriteRelativeJump(
        stub + kOffRoadNullGuardSize + originalSize,
        reinterpret_cast<void*>(GameMemory::Rebase(game::address::callsite::OffRoadTargetContinuation))
    );
    std::memcpy(stub + nullOffset, nullTarget, sizeof(nullTarget));
    CodePatcher::WriteRelativeJump(stub + nullOffset + sizeof(nullTarget), fallback);
    FlushInstructionCache(GetCurrentProcess(), stub, stubSize);

    std::uint8_t replacement[x86::RelativeBranchSize] = {x86::JumpRelative, 0, 0, 0, 0};
    const auto toStub = reinterpret_cast<std::intptr_t>(stub) - reinterpret_cast<std::intptr_t>(
                            code + x86::RelativeBranchSize);
    std::memcpy(replacement + 1, &toStub, sizeof(toStub));
    if (!CodePatcher::Patch(site, kExpectedOffRoadTargetInterfaces, replacement, sizeof(replacement), false))
    {
        VirtualFree(stub, 0, MEM_RELEASE);
        DebugWrite("failed to install off-road null perpetrator guard");
        return false;
    }
    m_hooks.m_pOffRoadPerpetratorGuard = stub;
    DebugWrite("off-road pursuit null perpetrator direction fallback installed");
    return true;
}

bool GameHookInstaller::InstallRacerDriveTaskArrestHook()
{
    if (m_hooks.m_bRacerDriveTaskArrestInstalled)
    {
        return true;
    }
    const auto original = GameMemory::Rebase(game::address::function::RacerDriveTaskUpdate);
    const auto* code = reinterpret_cast<const std::uint8_t*>(original);
    if (!GameMemory::IsExecutableAddress(code) || !GameMemory::IsReadable(
            code,
            sizeof(kExpectedRacerDriveTaskUpdatePrologue)
        ) || std::memcmp(
            code,
            kExpectedRacerDriveTaskUpdatePrologue,
            sizeof(kExpectedRacerDriveTaskUpdatePrologue)
        ) != 0)
    {
        DebugWrite("unsupported racer driving task; physics arrest hook disabled");
        return false;
    }
    const auto replacement = reinterpret_cast<std::uintptr_t>(m_callbacks.HookRacerDriveTaskUpdate);
    if (!CodePatcher::Patch(
        game::address::callsite::RacerDriveTaskUpdateSlot,
        reinterpret_cast<const std::uint8_t*>(&original),
        reinterpret_cast<const std::uint8_t*>(&replacement),
        sizeof(replacement),
        false
    ))
    {
        DebugWrite("racer driving task vtable mismatch; physics arrest hook disabled");
        return false;
    }
    m_hooks.m_bRacerDriveTaskArrestInstalled = true;
    DebugWrite("FREE ROAM arrested racer driving task override installed");
    return true;
}

bool GameHookInstaller::InstallVehicleForceStopOffHook()
{
    if (m_hooks.m_pVehicleForceStopOff)
    {
        return true;
    }
    constexpr auto address = game::address::function::VehicleForceStopOff;
    constexpr auto size = sizeof(kExpectedVehicleForceStopOffPrologue);
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(address));
    if (!GameMemory::IsExecutableAddress(target) || !GameMemory::MatchesBytes(
            target,
            kExpectedVehicleForceStopOffPrologue,
            size
        ))
    {
        DebugWrite("unsupported ForceStopOff signature; arrest stop guard disabled");
        return false;
    }
    // Two whole MOV instructions, with no relative operands.
    auto* trampoline = CodePatcher::CreateTrampoline(target, size);
    if (!trampoline)
    {
        return false;
    }
    std::uint8_t replacement[size];
    std::memset(replacement, x86::Nop, size);
    replacement[0] = x86::JumpRelative;
    const auto displacement = reinterpret_cast<std::intptr_t>(m_callbacks.HookVehicleForceStopOff) - reinterpret_cast<
                                  std::intptr_t>(target + x86::RelativeBranchSize);
    std::memcpy(replacement + 1, &displacement, sizeof(displacement));
    m_hooks.m_pVehicleForceStopOff = reinterpret_cast<VehicleForceStopOffFn>(trampoline);
    if (!CodePatcher::Patch(address, kExpectedVehicleForceStopOffPrologue, replacement, size, false))
    {
        m_hooks.m_pVehicleForceStopOff = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        DebugWrite("failed to install arrest stop guard");
        return false;
    }
    DebugWrite("FREE ROAM arrest ForceStopOff guard installed");
    return true;
}

bool GameHookInstaller::InstallKnockoutRacerDetour()
{
    if (m_hooks.m_pKnockoutRacer)
    {
        return true;
    }
    constexpr auto address = game::address::function::KnockoutRacer;
    constexpr std::size_t size = sizeof(kExpectedKnockoutRacerPrologue);
    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(address));
    if (!GameMemory::IsExecutableAddress(target) || !GameMemory::MatchesBytes(
            target,
            kExpectedKnockoutRacerPrologue,
            size
        ))
    {
        DebugWrite("KnockoutRacer signature mismatch; police elimination guard disabled");
        return false;
    }
    auto* trampoline = CodePatcher::CreateTrampoline(target, size);
    if (!trampoline)
    {
        return false;
    }
    std::uint8_t replacement[size];
    std::memset(replacement, x86::Nop, size);
    replacement[0] = x86::JumpRelative;
    const auto displacement = reinterpret_cast<std::intptr_t>(m_callbacks.HookKnockoutRacer) - reinterpret_cast<
                                  std::intptr_t>(target + x86::RelativeBranchSize);
    std::memcpy(replacement + 1, &displacement, sizeof(displacement));
    m_hooks.m_pKnockoutRacer = reinterpret_cast<KnockoutRacerFn>(trampoline);
    if (!CodePatcher::Patch(address, kExpectedKnockoutRacerPrologue, replacement, size, false))
    {
        m_hooks.m_pKnockoutRacer = nullptr;
        VirtualFree(trampoline, 0, MEM_RELEASE);
        return false;
    }
    DebugWrite("police player knockout guard installed");
    return true;
}

bool GameHookInstaller::InstallNotifyRaceFinishedDetour()
{
    if (m_hooks.m_bNotifyRaceFinishedInstalled)
    {
        return true;
    }
    auto* getRaceType = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::GetRaceType));
    if (!GameMemory::MatchesBytes(getRaceType, kExpectedGetRaceTypePrologue))
    {
        DebugWrite("race type resolver signature mismatch; " "police Sprint/Circuit rules disabled");
        return false;
    }

    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::NotifyRaceFinished));
    constexpr std::size_t stolenSize = sizeof(kExpectedNotifyRaceFinishedPrologue);
    if (!GameMemory::MatchesBytes(target, kExpectedNotifyRaceFinishedPrologue, stolenSize))
    {
        DebugWrite("NotifyRaceFinished signature mismatch; " "police race finish rules disabled");
        return false;
    }

    if (!CodePatcher::InstallDetour(
        target,
        stolenSize,
        m_callbacks.HookNotifyRaceFinished,
        m_hooks.m_pNotifyRaceFinished,
        m_hooks.m_pNotifyRaceFinishedTrampoline
    ))
    {
        return false;
    }

    m_hooks.m_bNotifyRaceFinishedInstalled = true;
    DebugWrite("police Sprint/Circuit finish-rule hook installed");
    return true;
}

bool GameHookInstaller::InstallRacerBustedUpdateRanksHook()
{
    if (m_hooks.m_bRacerBustedUpdateRanksInstalled)
    {
        return true;
    }

    const auto original = GameMemory::Rebase(game::address::function::RaceStatusUpdateRanks);
    const auto* originalCode = reinterpret_cast<const std::uint8_t*>(original);
    if (!GameMemory::IsExecutableAddress(originalCode) || !GameMemory::IsReadable(
            originalCode,
            sizeof(kExpectedRaceStatusUpdateRanksPrologue)
        ) || std::memcmp(
            originalCode,
            kExpectedRaceStatusUpdateRanksPrologue,
            sizeof(kExpectedRaceStatusUpdateRanksPrologue)
        ) != 0)
    {
        DebugWrite("unsupported speed.exe: race rank update mismatch; arrest guard disabled");
        return false;
    }

    constexpr auto address = game::address::callsite::RacerBustedUpdateRanks;
    std::uint8_t replacement[x86::RelativeBranchSize] = {x86::JumpRelative};
    const auto displacement = reinterpret_cast<std::intptr_t>(m_callbacks.HookRacerBustedUpdateRanks) - static_cast<
                                  std::intptr_t>(GameMemory::Rebase(address) + sizeof(replacement));
    std::memcpy(replacement + 1, &displacement, sizeof(displacement));
    if (!CodePatcher::Patch(address, kExpectedRacerBustedUpdateRanksJump, replacement, sizeof(replacement), false))
    {
        DebugWrite("racer busted rank update jump mismatch or not writable; arrest guard disabled");
        return false;
    }

    m_hooks.m_bRacerBustedUpdateRanksInstalled = true;
    DebugWrite("racer busted race parameters guard installed");
    return true;
}
} // namespace cpa::hooks
