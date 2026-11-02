#pragma once

#include <cstdint>

namespace NFSMWSDK::MW05::abi::input_native
{
// Both entries are thiscall, with no stack arguments and plain ret.
// Stolen instructions (6 and 5 bytes) contain no relative operands.
inline constexpr std::uintptr_t kNextInputEvent = 0x007F1D98;
inline constexpr std::uint8_t kNextInputEventPrefix[] = {0x8B, 0x89, 0xB0, 0, 0, 0};
inline constexpr std::uintptr_t kKeyboardUpdate = 0x006349B0;
inline constexpr std::uint8_t kKeyboardUpdatePrefix[] = {0x83, 0xEC, 0x0C, 0x55, 0x56};
// WM_ACTIVATEAPP stores wParam here at 6DB8A3. KeyboardDevice checks it
// at 6349C8 before polling; zero means the application is inactive.
inline constexpr std::uintptr_t kApplicationActive = 0x00982BEC;
inline constexpr std::uintptr_t kFocusCheckAddress = 0x006349C8;
inline constexpr std::uint8_t kFocusCheck[] = {0x39, 0x2D, 0xEC, 0x2B, 0x98, 0};
inline constexpr std::uintptr_t kKeyboardTypeAddress = 0x007F20ED;
inline constexpr std::uint8_t kKeyboardType[] = {0x6A, 0x01, 0xE8, 0x78, 0x11, 0, 0};
inline constexpr std::uintptr_t kKeyTransitionAddress = 0x007F2227;
inline constexpr std::uint8_t kKeyTransition[] = {
    0xC1, 0xE8, 0x07, 0xF7, 0xD0, 0x23, 0xC6, 0x83, 0xC8, 0x02
};
} // namespace NFSMWSDK::MW05::abi::input_native
