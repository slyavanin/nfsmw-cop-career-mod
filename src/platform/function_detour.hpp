#pragma once
#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "platform/x86.hpp"
#include <array>
#include <cstring>

namespace cpa
{
// The caller supplies a verified prologue of whole instructions without
// relative operands. Installed trampolines have process lifetime.
struct FunctionDetour final
{
    FunctionDetour() = default;
    FunctionDetour(const FunctionDetour&) = delete;
    FunctionDetour& operator=(const FunctionDetour&) = delete;
    std::uintptr_t address = 0;
    std::size_t size = 0;
    std::array<std::uint8_t, 16> original{};
    std::array<std::uint8_t, 16> patched{};
    void* trampoline = nullptr;

    bool Attach(std::uintptr_t target, const void* hook, const std::uint8_t* signature, std::size_t length)
    {
        if (!hook || !signature || address) { return false; }
        auto* code = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(target));
        if (length < x86::RelativeBranchSize || length > original.size() || !GameMemory::
            IsExecutableAddress(code) || !GameMemory::IsReadable(code, length) || std::memcmp(
                code,
                signature,
                length
            ))
        {
            return false;
        }
        auto* copy = static_cast<std::uint8_t*>(VirtualAlloc(
            nullptr,
            length + x86::RelativeBranchSize,
            MEM_COMMIT | MEM_RESERVE,
            PAGE_EXECUTE_READWRITE
        ));
        if (!copy)
        {
            return false;
        }
        std::memcpy(copy, code, length);
        CodePatcher::WriteRelativeJump(copy + length, code + length);
        FlushInstructionCache(GetCurrentProcess(), copy, length + x86::RelativeBranchSize);
        std::memcpy(original.data(), signature, length);
        patched.fill(x86::Nop);
        patched[0] = x86::JumpRelative;
        auto delta = reinterpret_cast<std::intptr_t>(hook) - reinterpret_cast<std::intptr_t>(
                         code + x86::RelativeBranchSize);
        std::memcpy(patched.data() + x86::RelativeDisplacementOffset, &delta, sizeof(delta));
        // Publish the trampoline before the entry jump becomes executable.
        trampoline = copy;
        if (!CodePatcher::Patch(target, original.data(), patched.data(), length, false))
        {
            trampoline = nullptr;
            VirtualFree(copy, 0, MEM_RELEASE);
            return false;
        }
        address = target;
        size = length;
        return true;
    }

    void Restore()
    {
        if (address)
        {
            if (CodePatcher::Patch(address, original.data(), patched.data(), size, true))
            {
                address = 0;
                size = 0;
            }
        }
        // A frontend callback may already be inside this trampoline.
        // Keep its allocation alive until the process exits.
    }
};

}
