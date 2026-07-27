#include <windows.h>

#include <cstdlib>

#include "audio/siren_math.hpp"
#include "core/calling_conventions.hpp"
#include "core/settings.hpp"
#include "nfs/game_memory.hpp"
#include "pursuit/player_attachable.hpp"
#include "pursuit/police_player_session.hpp"

namespace {

void Require(bool condition) {
    if (!condition) std::abort();
}

}  // namespace

int main() {
    Require(
        game::layout::PursuitIsPerpBusted == 0xE8u);
    Require(
        game::layout::PursuitPerpInSight == 0x114u);
    Require(
        game::layout::PursuitState == 0x218u);
    Require(game::slot::PursuitStatus == 69u);
    Require(game::slot::PursuitHudUnitCount == 52u);
    Require(
        game::layout::HudPursuitBoardArrestProgress == 0x40u);
    Require(
        game::layout::HudPursuitBoardUnitCount == 0x58u);
    Require(
        game::layout::RacerBustStateProgress == 0x3Cu);

    Require(cpa::ParseVirtualKey("1", 0) == '1');
    Require(cpa::ParseVirtualKey("f12", 0) == VK_F12);
    Require(cpa::ParseVirtualKey("NUMPAD4", 0) == VK_NUMPAD4);
    Require(cpa::ParseVirtualKey("0x31", 0) == '1');
    Require(cpa::ParseVirtualKey("CTRL", 0) == VK_CONTROL);
    Require(cpa::ParseVirtualKey("invalid", VK_SPACE) == VK_SPACE);

    Require(cpa::ClampSirenTimeScale(0.0f) == 1.0f);
    Require(cpa::ClampSirenTimeScale(0.01f) == 0.0625f);
    Require(cpa::ClampSirenTimeScale(8.0f) == 4.0f);
    Require(cpa::CalculateSirenPitchCents(0, 1.0f) == 0);
    Require(cpa::CalculateSirenPitchCents(100, 0.5f) == -1100);
    Require(cpa::CalculateSirenPitchCents(100, 2.0f) == 1300);

    cpa::PlayerAttachableAdapter attachable{};
    void* const owner = reinterpret_cast<void*>(0x500);
    void* const pursuitActivity =
        reinterpret_cast<void*>(0x600);
    void* const soundActivity =
        reinterpret_cast<void*>(0x700);
    attachable.SetComObject(owner);
    using AttachableActivityFn =
        bool(CPA_THISCALL*)(
            cpa::PlayerAttachableAdapter*, void*);
    const auto nativeAttach =
        reinterpret_cast<AttachableActivityFn>(
            attachable.vtable[1]);
    const auto nativeDetach =
        reinterpret_cast<AttachableActivityFn>(
            attachable.vtable[2]);
    const auto nativeContains =
        reinterpret_cast<AttachableActivityFn>(
            attachable.vtable[3]);
    Require(nativeAttach(&attachable, pursuitActivity));
    Require(attachable.AttachActivity(pursuitActivity));
    Require(attachable.AttachActivity(soundActivity));
    Require(attachable.ActivityCount() == 2);
    Require(nativeContains(&attachable, pursuitActivity));
    Require(attachable.ContainsActivity(soundActivity));
    Require(nativeDetach(&attachable, pursuitActivity));
    Require(!attachable.ContainsActivity(pursuitActivity));
    Require(attachable.ActivityCount() == 1);
    attachable.SetComObject(reinterpret_cast<void*>(0x800));
    Require(attachable.ActivityCount() == 0);
    Require(!attachable.ContainsActivity(soundActivity));

    cpa::PolicePlayerPursuitSession pursuit{};
    void* const player = reinterpret_cast<void*>(0x1000);
    void* const racer = reinterpret_cast<void*>(0x2000);
    void* const otherRacer = reinterpret_cast<void*>(0x3000);
    void* const nativePursuit = reinterpret_cast<void*>(0x4000);
    pursuit.SelectCandidate(racer);
    Require(
        pursuit.phase ==
        cpa::PolicePursuitPhase::Candidate);
    pursuit.BeginJoin(player, racer, 1234);
    Require(pursuit.IsJoining());
    Require(!pursuit.Activate(nativePursuit, otherRacer));
    pursuit.FailJoin();
    Require(pursuit.HasJoinFailed());
    pursuit.Reset();
    pursuit.SelectCandidate(racer);
    pursuit.BeginJoin(player, racer, 1234);
    Require(pursuit.Activate(nativePursuit, racer));
    Require(pursuit.IsActive());
    Require(pursuit.OwnsPursuit(nativePursuit));
    pursuit.SetCooldown(true);
    Require(
        pursuit.phase ==
        cpa::PolicePursuitPhase::Cooldown);
    pursuit.Finish();
    Require(!pursuit.IsActive());
    return 0;
}
