#pragma once
#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct PursuitHooks final
{
    // At 43189E, EBP is AICopManager and ESI is the IVehicle being removed.
    // Preserve native registers/flags while the cdecl predicate runs. If it
    // returns true, resume the roster loop at 431905; otherwise replay the
    // complete overwritten instructions and continue at 4318A6.
    static constexpr std::uint8_t CopCleanupStub[] = {
        0x9C, 0x60,                   // pushfd; pushad
        0x56, 0x55,                   // push esi; push ebp
        0xB8, 0, 0, 0, 0,             // mov eax, predicate
        0xFF, 0xD0,                   // call eax
        0x83, 0xC4, 0x08,             // add esp, 8
        0x84, 0xC0,                   // test al, al
        0x74, 0x07,                   // jz original cleanup
        0x61, 0x9D,                   // popad; popfd
        0xE9, 0, 0, 0, 0,             // jmp roster-loop continuation
        0x61, 0x9D,                   // popad; popfd
        0x56, 0x8B, 0xCD,             // push esi; mov ecx, ebp
        0xE8, 0, 0, 0, 0,             // call native removal
        0xE9, 0, 0, 0, 0              // jmp native post-removal path
    };
    static constexpr std::size_t CopCleanupPredicateOffset = 5;
    static constexpr std::size_t CopCleanupSkipJumpOffset = 20;
    static constexpr std::size_t CopCleanupRemovalCallOffset = 30;
    static constexpr std::size_t CopCleanupContinueJumpOffset = 35;

    static constexpr std::uint8_t CopManagerCreatePursuitStub[] = {
        0x8B,
        0x06,
        // mov eax, [esi]: task vtable
        0x51,
        // push ecx: native vehicle argument
        0x8B,
        0xCE,
        // mov ecx, esi: native this = task
        0xFF,
        0x50,
        0x78,
        // call [eax+78h]: register vehicle
        0x0F,
        0xB6,
        0xC0,
        // movzx eax, al: normalize native bool
        0x50,
        // push eax: retain result
        0x60,
        // pushad: preserve registers around helper
        0x8B,
        0x44,
        0x24,
        0x20,
        // mov eax, [esp+20h]: retained result
        0x50,
        // push eax: helper result argument
        0x56,
        // push esi: helper task argument
        0xB8,
        0,
        0,
        0,
        0,
        // mov eax, helper (patched below)
        0xFF,
        0xD0,
        // call eax
        0x83,
        0xC4,
        0x08,
        // add esp, 8: discard helper arguments
        0x61,
        // popad
        0x58,
        // pop eax: restore native result
        0xE9,
        0,
        0,
        0,
        0 // jmp native continuation (patched below)
    };
};
} // namespace NFSMWSDK::MW05::abi
