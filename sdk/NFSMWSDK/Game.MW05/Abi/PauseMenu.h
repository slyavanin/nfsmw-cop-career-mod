#pragma once
#include <cstdint>

namespace NFSMWSDK::MW05::abi
{
struct PauseMenu final
{
    // Pause_Main factory 570860 -> 54FE70 -> 546360. The latter calls
    // BuildOptions, then finalizes the native controller at 5463F1.
    static constexpr std::uintptr_t BuildOptions = 0x0052B4D0u;
    static constexpr std::uint8_t BuildSignature[] = {0x6A, 0xFF, 0x68, 0x3C, 0xF3, 0x86, 0x00};
    static constexpr std::uintptr_t ScreenVTable = 0x0089E5A0u;
    static constexpr std::uint8_t DestroyIconOptionSignature[] = {0x56, 0x8B, 0xF1, 0xE8, 0x18, 0, 0, 0};
    // GLOBAL/InGameA.bun: INGAME_ICON_QUIT_TO_FE, 64x64 DXT3,
    // texture record name at 0x15C4, key at 0x15DC. Door with an exit arrow.
    // Native pause builder passes it to 51DA00 at 52BEF6..52BEFD.
    // 0x520DE4E3 is INGAME_ICON_OPTIONS (gears), not a quit icon.
    static constexpr std::uint32_t ExitIcon = 0x4C9E34E6u;
    // Stock fallback label; the selected caption is localized by Present().
    static constexpr std::uint32_t ExitLabel = 0x2B5A03A8u;
};
}
