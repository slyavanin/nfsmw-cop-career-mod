#include "resource/lzc_resource_loader.hpp"
#include "platform/logger.hpp"
#include "platform/game_memory.hpp"
#include "platform/code_patch.hpp"
#include "platform/x86.hpp"
#include "platform/mw05/addresses.hpp"
#include "platform/mw05/executable_profile.hpp"
#include <cstring>
#include <windows.h>

namespace cpa
{
bool CLzcResourceLoader::Install(LogFn log)
{
    if (m_installed)
    {
        return s_instance == this;
    }
    if (s_instance && s_instance != this)
    {
        return false;
    }
    m_log = log;

    auto* target = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(game::address::function::CreateResourceFile));
    constexpr std::size_t stolenSize = sizeof(profile::kExpectedCreateResourceFilePrologue);
    if (!GameMemory::IsReadable(target, stolenSize) || std::memcmp(
            target,
            profile::kExpectedCreateResourceFilePrologue,
            stolenSize
        ) != 0)
    {
        NFSLogWarning("ResourceFile factory signature mismatch; custom resources disabled");
        return false;
    }

    auto* trampoline = CodePatcher::CreateTrampoline(target, stolenSize);
    if (!trampoline)
    {
        NFSLogError("could not allocate ResourceFile factory trampoline");
        return false;
    }

    const auto start = reinterpret_cast<StartResourceFileFn>(GameMemory::Rebase(
        game::address::function::StartResourceFile
    ));
    if (!GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(start)) || !GameMemory::IsReadable(
            reinterpret_cast<const void*>(start),
            sizeof(profile::kExpectedStartResourceFilePrologue)
        ) || std::memcmp(
            reinterpret_cast<const void*>(start),
            profile::kExpectedStartResourceFilePrologue,
            sizeof(profile::kExpectedStartResourceFilePrologue)
        ) != 0)
    {
        VirtualFree(trampoline, 0, MEM_RELEASE);
        NFSLogWarning("ResourceFile start method unavailable");
        return false;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(target, stolenSize, PAGE_EXECUTE_READWRITE, &oldProtect))
    {
        VirtualFree(trampoline, 0, MEM_RELEASE);
        NFSLogError("could not make ResourceFile factory writable");
        return false;
    }

    m_trampoline = trampoline;
    m_createOriginal = reinterpret_cast<CreateResourceFileFn>(trampoline);
    m_startResourceFile = start;
    s_instance = this;
    CodePatcher::WriteRelativeJump(target, reinterpret_cast<const void*>(&HookCreateResourceFile));
    for (std::size_t index = x86::RelativeBranchSize; index < stolenSize; ++index)
    {
        target[index] = x86::Nop;
    }
    DWORD ignored = 0;
    VirtualProtect(target, stolenSize, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), target, stolenSize);
    m_installed = true;
    NFSLog("declarative ResourceFile registry installed before native archive phases");
    return true;
}
}
