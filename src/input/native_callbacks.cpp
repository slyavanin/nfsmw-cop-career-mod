#include "game/game.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/function_detour.hpp"
#include "platform/mw05/input.hpp"
#include "platform/mw05/action_registry.hpp"

namespace cpa::nfs
{
namespace
{
// Both entries are thiscall, with no stack arguments and plain ret.
// Stolen instructions (6 and 5 bytes) contain no relative operands.
constexpr std::uintptr_t kNextInputEvent = 0x007F1D98;
constexpr std::uint8_t kNextInputEventPrefix[] = {0x8B, 0x89, 0xB0, 0, 0, 0};
constexpr std::uintptr_t kKeyboardUpdate = 0x006349B0;
constexpr std::uint8_t kKeyboardUpdatePrefix[] = {0x83, 0xEC, 0x0C, 0x55, 0x56};
// WM_ACTIVATEAPP stores wParam here at 6DB8A3. KeyboardDevice checks it
// at 6349C8 before polling; zero means the application is inactive.
constexpr std::uintptr_t kApplicationActive = 0x00982BEC;
constexpr std::uint8_t kFocusCheck[] = {0x39, 0x2D, 0xEC, 0x2B, 0x98, 0};
constexpr std::uint8_t kKeyboardType[] = {0x6A, 0x01, 0xE8, 0x78, 0x11, 0, 0};
constexpr std::uint8_t kKeyTransition[] = {
    0xC1, 0xE8, 0x07, 0xF7, 0xD0, 0x23, 0xC6, 0x83, 0xC8, 0x02
};
FunctionDetour nextEventDetour;
FunctionDetour keyboardUpdateDetour;
using NextEvent = native::InputEvent* (CPA_THISCALL*)(void*);
using KeyboardUpdate = void (CPA_THISCALL*)(void*);

native::InputEvent* CPA_FASTCALL OnNextInputEvent(void* input, void*)
{
    auto* event = reinterpret_cast<NextEvent>(nextEventDetour.trampoline)(input);
    if (GameMemory::IsReadable(event, sizeof(*event)) && event->category == 1 &&
        (event->action == 2 || event->action == 3) &&
        GameMemory::IsReadable(event->device, 0x0C))
    {
        const auto* device = static_cast<const std::uint32_t*>(event->device);
        // Mouse buttons use the same category/actions. Device type at +8
        // distinguishes the keyboard (7F20ED -> 7F326C -> 7F320F).
        if (device[2] == 1)
        {
            g_pGame->pInput->OnNativeInputEvent(
                static_cast<EInputKey>(event->scanCode),
                event->action == 2 ? EInputState::Pressed : EInputState::Released);
        }
    }
    return event;
}

void CPA_FASTCALL OnKeyboardUpdate(void* keyboard, void*)
{
    PrepareActionKeyboard(keyboard);
    reinterpret_cast<KeyboardUpdate>(keyboardUpdateDetour.trampoline)(keyboard);
    const auto* active = reinterpret_cast<const std::uint32_t*>(GameMemory::Rebase(kApplicationActive));
    g_pGame->pInput->OnNativeKeyboardUpdated(GameMemory::IsReadable(active) && *active != 0);
}
} // namespace

bool InstallInputHooks()
{
    if (!GameMemory::MatchesCode(0x006349C8, kFocusCheck) ||
        !GameMemory::MatchesCode(0x007F20ED, kKeyboardType) ||
        !GameMemory::MatchesCode(0x007F2227, kKeyTransition) ||
        !GameMemory::MatchesCode(kNextInputEvent, kNextInputEventPrefix) ||
        !GameMemory::MatchesCode(kKeyboardUpdate, kKeyboardUpdatePrefix))
    {
        return false;
    }
    if (!keyboardUpdateDetour.Attach(kKeyboardUpdate, reinterpret_cast<const void*>(&OnKeyboardUpdate),
                                    kKeyboardUpdatePrefix, sizeof(kKeyboardUpdatePrefix)))
    {
        return false;
    }
    if (!nextEventDetour.Attach(kNextInputEvent, reinterpret_cast<const void*>(&OnNextInputEvent),
                               kNextInputEventPrefix, sizeof(kNextInputEventPrefix)))
    {
        keyboardUpdateDetour.Restore();
        return false;
    }
    return true;
}
} // namespace cpa::nfs
