#include <NFSMODSDK/Game.MW05/Hud/PoliceNotificationsAbi.h>
#include "platform/logger.hpp"
#include "game/game_hook_installer.hpp"
#include "platform/sdk.hpp"
#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::hooks
{
namespace
{
using SetTakedownCountFn = void(NFSMOD_THISCALL*)(void*, int, std::uint32_t, int, int);
SetTakedownCountFn setTakedownCount = nullptr;
void* takedownTrampoline = nullptr;

void NFSMOD_FASTCALL SetPoliceTakedownCount(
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
        mw05::GetField<int>(board, mw05::layout::HudPursuitBoardTakedownCount - mw05::layout::HudInterface) = count;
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
        mw05::address::function::SetPursuitBoardTakedownCount
    ));
    if (!GameMemory::MatchesBytes(
            entry,
            mw05::abi::PoliceNotifications::SetPursuitBoardTakedownCountSignature,
            sizeof(mw05::abi::PoliceNotifications::SetPursuitBoardTakedownCountSignature)
        ) || !CodePatcher::InstallDetour(
            entry,
            sizeof(mw05::abi::PoliceNotifications::SetPursuitBoardTakedownCountSignature),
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
