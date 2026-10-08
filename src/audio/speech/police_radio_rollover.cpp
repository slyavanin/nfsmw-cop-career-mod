#include "platform/mw05/police_radio_observers.hpp"
#include "audio/speech/police_radio_controller.hpp"
#include "audio/sound_system.hpp"
#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "platform/logger.hpp"
#include "platform/calling_conventions.hpp"
#include "game/game.hpp"
#include "pursuit/pursuit.hpp"
#include "vehicle/vehicle.hpp"
#include "platform/mw05/native.hpp"
#include <array>
#include <cstring>

namespace cpa
{
namespace
{
using RadioObserverProfile = game::mw05::PoliceRadioObservers;
using UpdateFn = void(CPA_THISCALL*)(void*);
UpdateFn updateRollover = nullptr;
void* rolloverTrampoline = nullptr;
// Scoped to the synchronous native observer call, never retained between ticks.
native::ISimable* observedSimable = nullptr;
WorldVehicleRef lastTarget{};
void* lastFlow = nullptr;

native::ISimable* CPA_FASTCALL GetRolloverSimable(void* player, void*)
{
    if (observedSimable)
    {
        return observedSimable;
    }
    // Original IPlayer::GetSimable, slot 1. Racer mode keeps its native source.
    return GameMemory::GetVirtualFunction<native::ISimable*(CPA_THISCALL*)(void*)>(
        player,
        RadioObserverProfile::PlayerSimableSlot
    )(player);
}

void CPA_FASTCALL UpdateRollover(void* flow, void*)
{
    if (!g_pGame->pPursuit->ArePoliceRuntimeHooksActive())
    {
        lastTarget = {};
        lastFlow = nullptr;
        updateRollover(flow);
        return;
    }
    auto& sound = *g_pGame->pSound;
    const nfs::IPursuitView pursuit(sound.GetRadio().GetContextPursuit());
    const auto context = sound.pSpeech->ReadRuntimeState(sound.GetPlayerVoice().GetActivity());
    const auto target = pursuit.IsValid()
                            ? nfs::ISimableView(pursuit.GetTargetSimable()).GetVehicle()
                            : nfs::IVehicleView{};
    const bool ready = g_pGame->pWorld->IsAvailable() && sound.GetRadio().IsActive() && target.IsValid() && target.
                       IsActive() && !pursuit.IsPerpBusted() && !pursuit.IsInCooldown() && context.readable && context.
                       pursuit == pursuit.GetNativeObject() && context.aiPursuit == pursuit.GetNativeObject();
    const auto reference = ready ? g_pGame->pWorld->TrackVehicle(target) : WorldVehicleRef{};
    if (!reference.handle || lastFlow != flow || reference.handle != lastTarget.handle || reference.generation !=
        lastTarget.generation)
    {
        // 70A7C0/70A7CF: native flip duration uses the game's tick counter,
        // not GetTickCount. A new target must not inherit the old car's timer.
        game::GetField<std::uint32_t>(flow, RadioObserverProfile::RolloverStartTick) = *reinterpret_cast<const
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
        Logger::Write("police radio rollover observer: unsupported native code", true);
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
        Logger::Write("police radio rollover observer: hook installation failed", true);
        return;
    }
    Logger::Write("police radio rollover observer: selected offender replaces LocalPlayer physics", true);
}
}
