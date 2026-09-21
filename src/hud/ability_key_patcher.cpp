#include "platform/mw05/ability_key.hpp"
#include "hud/ability_key_patcher.hpp"
#include "platform/x86.hpp"

#include <cstring>
#include "platform/game_memory.hpp"

namespace cpa::hooks
{
namespace
{
constexpr unsigned kMaximumPatchAttempts = 10;
constexpr DWORD kPatchRetryIntervalMs = 1000;
} // namespace
namespace
{
std::uint8_t* FindAbilityKeyInstruction(
    std::uint8_t* imageBase,
    std::size_t imageSize,
    std::uint8_t originalKey,
    std::uint8_t configuredKey
)
{
    std::uint8_t* found = nullptr;
    auto* cursor = imageBase;
    auto* imageEnd = imageBase + imageSize;

    while (cursor < imageEnd)
    {
        MEMORY_BASIC_INFORMATION mbi{};
        if (!VirtualQuery(cursor, &mbi, sizeof(mbi)))
        {
            break;
        }
        auto* regionBegin = static_cast<std::uint8_t*>(mbi.BaseAddress);
        auto* regionEnd = regionBegin + mbi.RegionSize;
        if (regionEnd > imageEnd)
        {
            regionEnd = imageEnd;
        }
        if (regionBegin < imageBase)
        {
            regionBegin = imageBase;
        }

        if (mbi.State == MEM_COMMIT && !(mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
            GameMemory::IsExecutableProtection(mbi.Protect))
        {
            for (auto* p = regionBegin; p + x86::PushImmediateByteSize + sizeof(
                                            game::mw05::AbilityKey::KeyStateInstructionSuffix) <= regionEnd; ++p)
            {
                if (p[0] != x86::PushImmediateByte || (p[1] != originalKey && p[1] != configuredKey) || std::memcmp(
                        p + x86::PushImmediateByteSize,
                        game::mw05::AbilityKey::KeyStateInstructionSuffix,
                        sizeof(game::mw05::AbilityKey::KeyStateInstructionSuffix)
                    ) != 0)
                {
                    continue;
                }
                // Ambiguous signatures are rejected instead of patching an
                // unrelated GetAsyncKeyState call.
                if (found && found != p)
                {
                    return nullptr;
                }
                found = p;
            }
        }
        if (regionEnd <= cursor)
        {
            break;
        }
        cursor = regionEnd;
    }
    return found;
}
} // namespace

void AbilityKeyPatcher::Update(AbilityKeyBinding* bindings, std::size_t count, LogSink log)
{
    if (m_installed || m_attempts >= kMaximumPatchAttempts)
    {
        return;
    }
    const DWORD now = GetTickCount();
    if (static_cast<LONG>(m_nextAttempt - now) > 0)
    {
        return;
    }
    m_nextAttempt = now + kPatchRetryIntervalMs;
    ++m_attempts;

    auto* reworkBase = reinterpret_cast<std::uint8_t*>(GetModuleHandleA("ReworkExtras.asi"));
    if (!reworkBase || !GameMemory::IsReadable(reworkBase, sizeof(IMAGE_DOS_HEADER)))
    {
        return;
    }
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(reworkBase);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || !GameMemory::IsReadable(
            reworkBase + dos->e_lfanew,
            sizeof(IMAGE_NT_HEADERS32)
        ))
    {
        return;
    }
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(reworkBase + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE)
    {
        return;
    }
    const std::size_t imageSize = nt->OptionalHeader.SizeOfImage;

    for (std::size_t index = 0; index < count; ++index)
    {
        auto& binding = bindings[index];
        binding.instruction = FindAbilityKeyInstruction(
            reworkBase,
            imageSize,
            static_cast<std::uint8_t>(binding.originalKey),
            static_cast<std::uint8_t>(binding.configuredKey)
        );
        if (!binding.instruction)
        {
            if (!m_mismatchLogged)
            {
                if (log)
                {
                    log("Rework Extras ability keys not unpacked yet; retrying scan");
                }
                m_mismatchLogged = true;
            }
            return;
        }
    }

    for (std::size_t index = 0; index < count; ++index)
    {
        const auto& binding = bindings[index];
        auto* instruction = binding.instruction;
        DWORD oldProtect = 0;
        if (!VirtualProtect(instruction, x86::PushImmediateByteSize, PAGE_EXECUTE_READWRITE, &oldProtect))
        {
            return;
        }
        instruction[1] = static_cast<std::uint8_t>(binding.configuredKey);
        DWORD ignored = 0;
        VirtualProtect(instruction, x86::PushImmediateByteSize, oldProtect, &ignored);
        FlushInstructionCache(GetCurrentProcess(), instruction, x86::PushImmediateByteSize);
    }
    m_installed = true;
    if (log)
    {
        log("Rework Extras police ability keys patched from INI");
    }
}
} // namespace cpa::hooks
