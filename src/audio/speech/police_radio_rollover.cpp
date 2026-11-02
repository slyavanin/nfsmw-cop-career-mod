#include <NFSMODSDK/Game.MW05/Audio/PoliceRadioObserversAbi.h>
#include "audio/speech/police_radio_controller.hpp"
#include "audio/sound_system.hpp"
#include "platform/sdk.hpp"
#include "platform/logger.hpp"
#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/Pursuit/Pursuit.h>
#include <NFSMODSDK/Game.MW05/Vehicle/Vehicle.h>
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <array>
#include <cstring>

namespace cpa
{
namespace
{
using RadioObserverProfile = mw05::abi::PoliceRadioObservers;
using UpdateFn = void(NFSMOD_THISCALL*)(void*);
UpdateFn updateRollover = nullptr;
void* rolloverTrampoline = nullptr;
// Scoped to the synchronous native observer call, never retained between ticks.
native::ISimable* observedSimable = nullptr;
WorldVehicleRef lastTarget{};
void* lastFlow = nullptr;

native::ISimable* NFSMOD_FASTCALL GetRolloverSimable(void* player, void*)
{
    if (observedSimable)
    {
        return observedSimable;
    }
    // Original IPlayer::GetSimable, slot 1. Racer mode keeps its native source.
    return GameMemory::GetVirtualFunction<native::ISimable*(NFSMOD_THISCALL*)(void*)>(
        player,
        RadioObserverProfile::PlayerSimableSlot
    )(player);
}

void NFSMOD_FASTCALL UpdateRollover(void* flow, void*)
{
    if (!g_pGame->pPursuit->ArePoliceRuntimeHooksActive())
    {
        lastTarget = {};
        lastFlow = nullptr;
        updateRollover(flow);
        return;
    }
    auto& sound = *g_pGame->pSound;
    const nfs::IPursuit pursuit(sound.GetRadio().GetContextPursuit());
    const auto context = sound.pSpeech->ReadRuntimeState(sound.GetPlayerVoice().GetActivity());
    const auto target = pursuit.IsValid()
                            ? nfs::ISimable(pursuit.GetTargetSimable()).GetVehicle()
                            : nfs::IVehicle{};
    const bool ready = g_pGame->pWorld->IsAvailable() && sound.GetRadio().IsActive() && target.IsValid() && target.
                       IsActive() && !pursuit.IsPerpBusted() && !pursuit.IsInCooldown() && context.readable && context.
                       pursuit == pursuit.GetNativeObject() && context.aiPursuit == pursuit.GetNativeObject();
    const auto reference = ready ? g_pGame->pWorld->TrackVehicle(target) : WorldVehicleRef{};
    if (!reference.handle || lastFlow != flow || reference.handle != lastTarget.handle || reference.generation !=
        lastTarget.generation)
    {
        // 70A7C0/70A7CF: native flip duration uses the game's tick counter,
        // not GetTickCount. A new target must not inherit the old car's timer.
        mw05::GetField<std::uint32_t>(flow, RadioObserverProfile::RolloverStartTick) = *reinterpret_cast<const
            std::uint32_t*>(GameMemory::Rebase(RadioObserverProfile::SimulationTick));
        lastFlow = flow;
        lastTarget = reference;
    }
    if (!reference.handle)
    {
        return; // Never fall back to the police car here.
    }
    const auto previous = observedSimable;
    observedSimable = target.GetSimable().GetNativeObject();
    updateRollover(flow);
    observedSimable = previous;
}
}

void PoliceRadioController::InstallRolloverObservationHook()
{
    static bool attempted = false;
    if (attempted)
    {
        return;
    }
    attempted = true;
    // 70A760: sub esp,10h; push esi; mov esi,[993CC8h]. Whole instructions,
    // no relative operands. The observer tests IRigidBody::GetUpVector.y,
    // then calls EAXCop slot 98 (CollWorld_Flip) at 70A82B.

    // 70A797: mov edx,[ecx]; call [edx+4], IPlayer::GetSimable.

    auto* entry = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(RadioObserverProfile::RolloverObserver));
    if (!GameMemory::MatchesBytes(
            entry,
            RadioObserverProfile::RolloverObserverSignature,
            sizeof(RadioObserverProfile::RolloverObserverSignature)
        ) || !GameMemory::MatchesCode(
            RadioObserverProfile::RolloverPlayerQuery,
            RadioObserverProfile::RolloverPlayerQuerySignature
        ))
    {
        NFSLogAlways("police radio rollover observer: unsupported native code");
        return;
    }
    std::array<std::uint8_t, 5> call{0xE8};
    const auto displacement = static_cast<std::int32_t>(
        reinterpret_cast<std::uintptr_t>(&GetRolloverSimable) - GameMemory::Rebase(
            RadioObserverProfile::RolloverPlayerQuery
        ) - call.size());
    std::memcpy(call.data() + 1, &displacement, sizeof(displacement));
    if (!CodePatcher::Patch(
            RadioObserverProfile::RolloverPlayerQuery,
            RadioObserverProfile::RolloverPlayerQuerySignature,
            call.data(),
            call.size(),
            false
        ) || !CodePatcher::InstallDetour(
            entry,
            sizeof(RadioObserverProfile::RolloverObserverSignature),
            &UpdateRollover,
            updateRollover,
            rolloverTrampoline
        ))
    {
        NFSLogAlways("police radio rollover observer: hook installation failed");
        return;
    }
    NFSLogAlways("police radio rollover observer: selected offender replaces LocalPlayer physics");
}
}
