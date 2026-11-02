#include "game/game.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Input/InputEvent.h>
#include "input/input_hooks.hpp"
#include <NFSMODSDK/Game.MW05/Input/InputAbi.h>
#include <NFSMODSDK/Game.MW05/Action/ActionRegistryAbi.h>
#include "action/action_hooks.hpp"

namespace cpa::nfs
{
namespace
{
using namespace mw05::abi::input_native;

FunctionDetour nextEventDetour;
FunctionDetour keyboardUpdateDetour;
using NextEvent = mw05::InputEvent* (NFSMOD_THISCALL*)(void*);
using KeyboardUpdate = void (NFSMOD_THISCALL*)(void*);

mw05::InputEvent* NFSMOD_FASTCALL OnNextInputEvent(void* input, void*)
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

void NFSMOD_FASTCALL OnKeyboardUpdate(void* keyboard, void*)
{
    PrepareActionKeyboard(keyboard);
    reinterpret_cast<KeyboardUpdate>(keyboardUpdateDetour.trampoline)(keyboard);
    const auto* active = reinterpret_cast<const std::uint32_t*>(GameMemory::Rebase(kApplicationActive));
    g_pGame->pInput->OnNativeKeyboardUpdated(GameMemory::IsReadable(active) && *active != 0);
}
} // namespace

bool InstallInputHooks()
{
    if (!GameMemory::MatchesCode(kFocusCheckAddress, kFocusCheck) ||
        !GameMemory::MatchesCode(kKeyboardTypeAddress, kKeyboardType) ||
        !GameMemory::MatchesCode(kKeyTransitionAddress, kKeyTransition) ||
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
