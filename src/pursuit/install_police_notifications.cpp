#include "platform/mw05/police_notifications.hpp"
#include "platform/logger.hpp"
#include "game/game_hook_installer.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "game/game.hpp"
#include "platform/mw05/native.hpp"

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
    if (g_pGame && g_pGame->pPursuit && g_pGame->pPursuit->ArePoliceRuntimeHooksActive())
    {
        // 595CB4: the setter's model update, relative to its secondary
        // interface. Keep it current without the racer's reward popup.
        // Do not touch IPursuit counters, Bounty, Heat or police radio.
        game::GetField<int>(board, game::layout::HudPursuitBoardTakedownCount - game::layout::HudInterface) = count;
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

    auto* entry = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(
        game::address::function::SetPursuitBoardTakedownCount
    ));
    if (!GameMemory::MatchesBytes(
            entry,
            game::mw05::PoliceNotifications::SetPursuitBoardTakedownCountSignature,
            sizeof(game::mw05::PoliceNotifications::SetPursuitBoardTakedownCountSignature)
        ) || !CodePatcher::InstallDetour(
            entry,
            sizeof(game::mw05::PoliceNotifications::SetPursuitBoardTakedownCountSignature),
            &SetPoliceTakedownCount,
            setTakedownCount,
            takedownTrampoline
        ))
    {
        NFSLogWarning("police takedown notification hook unavailable");
        return false;
    }
    NFSLogDebug("racer takedown reward notifications suppressed for police player");
    return true;
}
}
