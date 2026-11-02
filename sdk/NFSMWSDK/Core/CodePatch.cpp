#include <NFSMWSDK/Core/CodePatch.h>
#include <NFSMWSDK/Core/X86.h>

#include <windows.h>

#include <cstring>

#include <NFSMWSDK/Core/GameMemory.h>

namespace NFSMWSDK
{
void CodePatcher::WriteRelativeJump(std::uint8_t* instruction, const void* destination)
{
    instruction[0] = x86::JumpRelative;
    const auto displacement = reinterpret_cast<std::intptr_t>(destination) - reinterpret_cast<std::intptr_t>(
                                  instruction + x86::RelativeBranchSize);
    std::memcpy(instruction + x86::RelativeDisplacementOffset, &displacement, sizeof(displacement));
}

std::uint8_t* CodePatcher::CreateTrampoline(std::uint8_t* target, std::size_t stolenSize)
{
    if (stolenSize < x86::RelativeBranchSize || !GameMemory::IsReadable(target, stolenSize))
    {
        return nullptr;
    }
    const auto size = stolenSize + x86::RelativeBranchSize;
    auto* trampoline = static_cast<std::uint8_t*>(VirtualAlloc(
        nullptr,
        size,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_EXECUTE_READWRITE
    ));
    if (trampoline)
    {
        std::memcpy(trampoline, target, stolenSize);
        WriteRelativeJump(trampoline + stolenSize, target + stolenSize);
        FlushInstructionCache(GetCurrentProcess(), trampoline, size);
    }
    return trampoline;
}

bool CodePatcher::RedirectJump(std::uint8_t* target, const void* destination, std::size_t size)
{
    if (size < x86::RelativeBranchSize)
    {
        return false;
    }
    DWORD oldProtect = 0;
    if (!VirtualProtect(target, size, PAGE_EXECUTE_READWRITE, &oldProtect))
    {
        return false;
    }
    WriteRelativeJump(target, destination);
    std::memset(target + x86::RelativeBranchSize, x86::Nop, size - x86::RelativeBranchSize);
    DWORD ignored = 0;
    VirtualProtect(target, size, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), target, size);
    return true;
}

bool CodePatcher::Patch(
    std::uintptr_t preferredAddress,
    const std::uint8_t* expected,
    const std::uint8_t* replacement,
    std::size_t size,
    bool restoring
)
{
    auto* address = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(preferredAddress));
    const auto* required = restoring ? replacement : expected;
    const auto* value = restoring ? expected : replacement;
    if (!GameMemory::MatchesBytes(address, required, size))
    {
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(address, size, PAGE_EXECUTE_READWRITE, &oldProtect))
    {
        return false;
    }
    std::memcpy(address, value, size);
    DWORD ignored = 0;
    VirtualProtect(address, size, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), address, size);
    return true;
}

void CodePatcher::ReleaseTrampoline(std::uint8_t* trampoline)
{
    VirtualFree(trampoline, 0, MEM_RELEASE);
}
} // namespace NFSMWSDK
