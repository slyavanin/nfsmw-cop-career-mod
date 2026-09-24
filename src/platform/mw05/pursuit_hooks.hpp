#pragma once
#include <cstdint>

namespace game::mw05
{
struct PursuitHooks final
{
    static constexpr std::uint8_t HelicopterTargetLevelProfileSignature[] = {0x8B, 0x06, 0x8B, 0xCE, 0xFF, 0x50, 0x10};
    static constexpr std::uint8_t HelicopterTargetLevelContinuationSignature[] = {
        0x85,
        0xC0,
        0x74,
        0x1B,
        0x8B,
        0x48,
        0x08
    };
    static constexpr std::uint8_t HelicopterPursuitLevelProfileSignature[] = {0x8B, 0x10, 0x8B, 0xC8, 0xFF, 0x52, 0x10};
    static constexpr std::uint8_t HelicopterPursuitLevelContinuationSignature[] = {
        0x85,
        0xC0,
        0x0F,
        0x84,
        0xFA,
        0x00,
        0x00,
        0x00
    };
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
} // namespace game::mw05
