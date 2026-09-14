#include "hooks/game_hook_installer.hpp"
#include "core/calling_conventions.hpp"
#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "game/game.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::hooks
{
namespace
{
using SetTakedownCountFn = void(CPA_THISCALL*)(void*, int, std::uint32_t, int, int);
SetTakedownCountFn setTakedownCount = nullptr;
void* takedownTrampoline = nullptr;

void CPA_FASTCALL SetPoliceTakedownCount(
    void* board,
    void*,
    int count,
    std::uint32_t vehicleClass,
    int multiplier,
    int points
)
{
    if (g_pGame && g_pGame->pPursuit && g_pGame->pPursuit->PoliceRuntimeHooksActive())
    {
        // 595CB4: the setter's model update, relative to its secondary
        // interface. Keep it current without the racer's reward popup.
        // Do not touch IPursuit counters, Bounty, Heat or police radio.
        game::Field<int>(board, game::layout::HudPursuitBoardTakedownCount - game::layout::HudInterface) = count;
        return;
    }
    setTakedownCount(board, count, vehicleClass, multiplier, points);
}
}

bool GameHookInstaller::InstallPoliceTakedownNotificationHook()
{
    if (setTakedownCount)
    {
        return true;
    }
    // sub esp,40h; push ebx; mov ebx,[esp+48h]. Whole instructions with no
    // relative operands. Four stack arguments, original epilogue ret 10h.
    constexpr std::uint8_t expected[] = {0x83, 0xEC, 0x40, 0x53, 0x8B, 0x5C, 0x24, 0x48};
    auto* entry = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        game::address::function::SetPursuitBoardTakedownCount
    ));
    if (!GameMemory::MatchesBytes(entry, expected, sizeof(expected)) || !CodePatcher::InstallDetour(
            entry,
            sizeof(expected),
            &SetPoliceTakedownCount,
            setTakedownCount,
            takedownTrampoline
        ))
    {
        DebugWrite("police takedown notification hook unavailable");
        return false;
    }
    DebugWrite("racer takedown reward notifications suppressed for police player");
    return true;
}
}
