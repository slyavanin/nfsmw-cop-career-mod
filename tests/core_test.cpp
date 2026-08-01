#include <windows.h>

#include <cstdlib>

#include "audio/police_pursuit_music.hpp"
#include "audio/police_siren.hpp"
#include "audio/siren_math.hpp"
#include "core/calling_conventions.hpp"
#include "core/settings.hpp"
#include "nfs/cop_manager.hpp"
#include "nfs/game_memory.hpp"
#include "nfs/hud_minimap.hpp"
#include "nfs/hud_widgets.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/race_status.hpp"
#include "nfs/vehicle.hpp"
#include "pursuit/player_attachable.hpp"
#include "pursuit/player_pursuit_ai.hpp"
#include "pursuit/police_player_session.hpp"
#include "pursuit/police_pursuit_continuation.hpp"
#include "pursuit/police_target_selector.hpp"
#include "pursuit/racer_heat_controller.hpp"
#include "race/police_race.hpp"
#include "race/police_race_controller.hpp"
#include "runtime/police_player_lifecycle.hpp"

namespace {

void Require(bool condition) {
    if (!condition) std::abort();
}

}  // namespace

int main() {
    Require(
        game::address::function::FEngSetFormattedText ==
        0x005253B0u);
    Require(
        game::address::function::FEngSetNamedFormattedText ==
        0x005252D0u);
    Require(
        game::address::function::FEngShowObject ==
        0x00514CC0u);
    Require(
        game::address::function::FEngHideObject ==
        0x00514C70u);
    Require(
        game::address::function::FEngSetObjectCenter ==
        0x00525050u);
    Require(
        game::address::function::FEngLoadPackage ==
        0x00516990u);
    Require(
        game::address::callsite::HudPackageLoad ==
        0x005A6754u);
    Require(
        game::address::function::FEngIsPackageLoaded ==
        0x00516B50u);
    Require(
        game::address::function::FEngFindTextObject ==
        0x005251E0u);
    Require(
        game::address::global::FEngManager ==
        0x0091CADCu);
    Require(
        game::layout::GenericMessageSecondLine ==
        0x40u);
    Require(game::layout::FEObjectType == 0x18u);
    Require(
        game::layout::FEObjectRenderState == 0x2Cu);
    Require(
        game::layout::FERenderStateCenterX == 0x1Cu);
    Require(
        game::layout::FERenderStateCenterY == 0x20u);
    Require(
        game::layout::FERenderStateScaleX == 0x38u);
    Require(
        game::layout::FERenderStateScaleY == 0x3Cu);
    {
        alignas(void*) std::uint8_t textStorage[0x40]{};
        alignas(float) std::uint8_t renderStorage[0x40]{};
        game::Field<int>(
            textStorage,
            game::layout::FEObjectType) =
            game::layout::FEObjectTypeText;
        game::Field<void*>(
            textStorage,
            game::layout::FEObjectRenderState) =
            renderStorage;
        game::Field<float>(
            renderStorage,
            game::layout::FERenderStateCenterX) =
            123.0f;
        game::Field<float>(
            renderStorage,
            game::layout::FERenderStateCenterY) =
            45.0f;

        cpa::nfs::CFEText text(textStorage);
        float x = 0.0f;
        float y = 0.0f;
        Require(text.IsValid());
        Require(text.IsVisible());
        Require(text.GetCenter(x, y));
        Require(x == 123.0f);
        Require(y == 45.0f);
        game::Field<std::uint32_t>(
            textStorage,
            game::layout::FEObjectFlags) =
            game::layout::FEObjectHidden;
        Require(!text.IsVisible());
    }
    Require(game::layout::RaceCount == 0x1958u);
    Require(game::layout::RaceIsLoading == 0x195Cu);
    Require(game::layout::RacePlayMode == 0x1960u);
    Require(game::layout::RaceParameters == 0x1968u);
    Require(game::layout::RaceTimerRunning == 0x1978u);
    Require(game::layout::RaceActivelyRacing == 0x198Au);
    Require(game::layout::RacerBusted == 0x1Fu);
    Require(
        game::layout::RacerChallengeComplete == 0x20u);
    Require(game::layout::RacerFinished == 0x21u);
    Require(
        game::layout::RacerDidNotFinish == 0x190u);
    Require(
        game::address::function::GetRaceType ==
        0x005FAA20u);
    Require(
        game::address::function::NotifyRaceFinished ==
        0x006119F0u);
    Require(
        game::address::function::ShowRaceOverMessage ==
        0x006120C0u);
    Require(
        game::address::function::AllocateEvent ==
        0x00627400u);
    Require(
        game::address::function::
            ConstructShowResultsEvent ==
        0x00642140u);
    Require(
        game::address::function::
            RaceStatusSetActivelyRacing ==
        0x00604050u);
    Require(
        game::address::function::
            SetPerpetratorHeat ==
        0x00409060u);
    Require(
        game::address::function::
            GetRaceMaximumHeatLevel ==
        0x005FC2C0u);
    Require(
        game::slot::PerpetratorGetHeat == 1u);
    Require(
        game::slot::PerpetratorSetHeat == 2u);
    Require(
        game::slot::PerpetratorLevelProfile == 4u);
    Require(
        game::slot::PerpetratorSupportProfile == 5u);
    Require(
        game::address::function::MusicFlowSetControl ==
        0x004DFB80u);
    Require(
        game::layout::PursuitIsPerpBusted == 0xE8u);
    Require(
        game::layout::PursuitPerpInSight == 0x114u);
    Require(
        game::layout::PursuitState == 0x218u);
    Require(
        game::layout::PursuitStateTimer == 0x21Cu);
    Require(game::slot::PursuitStatus == 69u);
    Require(game::slot::PursuitHudUnitCount == 52u);
    Require(
        game::slot::PursuitCooldownSecondsRemaining == 7u);
    Require(game::slot::PursuitArrestProgress == 24u);
    Require(
        game::layout::PursuitCooldownSecondsRemaining == 0xFCu);
    Require(
        cpa::nfs::CHudMinimap::ResolvePolicePlayerColor(
            cpa::nfs::ePPMS_Patrol, 0u) ==
        0xFFCCCCCCu);
    Require(
        cpa::nfs::CHudMinimap::ResolvePolicePlayerColor(
            cpa::nfs::ePPMS_Pursuit, 1u) ==
        0xFF0000FFu);
    Require(
        cpa::nfs::CHudMinimap::ResolvePolicePlayerColor(
            cpa::nfs::ePPMS_Pursuit, 5u) ==
        0xFFA00000u);
    Require(
        cpa::nfs::CHudMinimap::ResolvePolicePlayerColor(
            cpa::nfs::ePPMS_Pursuit, 3u) ==
        0xFFCCCCCCu);
    Require(
        game::address::function::GetVehicleInterfaceHandle ==
        0x004040E0u);
    Require(
        game::address::callsite::CopManagerAddVehicle ==
        0x0043EE8Fu);
    Require(
        game::address::function::SoundAiAddNewCop ==
        0x0071FA90u);
    Require(
        game::address::function::SoundAiRemoveCop ==
        0x007159D0u);
    Require(
        game::address::function::SoundAiSyncPursuit ==
        0x00704E70u);
    Require(
        game::address::function::
            SoundAiMessageAiPerpBusted ==
        0x0070AD10u);
    Require(
        game::address::function::
            EaxCopReportPursuitStart ==
        0x00717DC0u);
    Require(
        game::address::function::
            EaxCopSetupBullhorn ==
        0x00718DF0u);
    Require(
        game::address::function::
            EaxCopReportSuspectUTurn ==
        0x00718FF0u);
    Require(
        game::address::function::
            EaxCopReportSuspectBehaviour ==
        0x00719060u);
    Require(
        game::address::function::
            EaxCopReportSuspectBrake ==
        0x007199D0u);
    Require(
        game::address::function::SoundAiMakeLeader ==
        0x00713310u);
    Require(
        game::address::function::
            SoundAiStrategyFlowUpdate ==
        0x00719CC0u);
    Require(
        game::address::callsite::SoundAiSyncPursuit ==
        0x00720887u);
    Require(
        game::layout::SoundAiActivityInterface == 0x2Cu);
    Require(
        game::layout::SoundAiActorMapBegin == 0x5Cu);
    Require(
        game::layout::SoundAiLatestCop == 0x100u);
    Require(
        game::layout::SoundAiDispatch == 0xD8u);
    Require(
        game::layout::SoundAiLeader == 0xDCu);
    Require(
        game::layout::SoundAiPursuit == 0x130u);
    Require(
        game::layout::SoundAiAiPursuit == 0x134u);
    Require(
        game::layout::SoundAiFocus == 0x138u);
    Require(
        game::layout::SoundAiPursuitState == 0x1D4u);
    Require(
        game::layout::SoundAiFlags == 0x54u);
    Require(
        game::layout::SoundAiFlagBusted == 0x80u);
    Require(game::layout::SoundAiFocusPursuit == 1);
    Require(game::layout::SoundAiFocusStrategy == 2);
    Require(game::layout::SoundAiFocusAnytime == 5);
    Require(game::layout::SoundAiFocusLost == 666);
    Require(game::layout::SoundAiFocusTerminal == 999);
    Require(game::layout::EaxCopState == 0x0Cu);
    Require(
        game::layout::SoundAiStrategyFlow == 0x200u);
    Require(
        game::layout::StrategyFlowStage == 0x0Cu);
    Require(
        game::layout::AudioManagerMusicContext == 0x24u);
    Require(
        game::layout::
            AudioManagerPursuitScoreReferences ==
        0x28u);
    Require(
        game::address::vtable::EaxDispatch ==
        0x008B1E18u);
    Require(
        game::address::vtable::StrategyFlow ==
        0x008B1EE0u);
    Require(
        game::address::global::SoundAi == 0x00993CC8u);
    Require(
        game::address::vtable::EaxCop == 0x008B1FA0u);
    Require(
        game::slot::EaxCopReportPursuitStart == 32u);
    Require(
        game::slot::EaxCopSetupBullhorn == 75u);
    Require(
        game::slot::EaxCopReportSuspectUTurn == 51u);
    Require(
        game::slot::EaxCopReportSuspectBehaviour == 79u);
    Require(
        game::slot::EaxCopReportSuspectBrake == 80u);
    Require(
        game::layout::HudPursuitBoardArrestProgress == 0x40u);
    Require(
        game::layout::HudPursuitBoardUnitCount == 0x58u);
    Require(
        game::layout::RacerBustStateProgress == 0x3Cu);

    cpa::nfs::CRaceStatus emptyRaceStatus{};
    Require(!emptyRaceStatus.IsValid());
    Require(!emptyRaceStatus.IsRaceTimerRunning());
    Require(emptyRaceStatus.GetRacerCount() == 0);
    Require(!emptyRaceStatus.GetRacer(0).IsValid());
    Require(
        emptyRaceStatus.GetMaximumHeatLevel() ==
        0.0f);

    alignas(void*) std::uint8_t raceStatusStorage[
        game::layout::RaceActivelyRacing + 1]{};
    cpa::nfs::CRaceStatus raceStatus(
        raceStatusStorage);
    game::Field<int>(
        raceStatusStorage,
        game::layout::RacePlayMode) =
        cpa::nfs::eRPM_Racing;
    game::Field<std::uint8_t>(
        raceStatusStorage,
        game::layout::RaceActivelyRacing) = 1u;
    Require(raceStatus.IsRacing());
    Require(!raceStatus.IsRaceTimerRunning());
    game::Field<std::uint8_t>(
        raceStatusStorage,
        game::layout::RaceTimerRunning) = 1u;
    Require(raceStatus.IsRaceTimerRunning());

    Require(
        cpa::CRacerHeatController::ClampMinimum(
            3.0f, 5.0f) == 3.0f);
    Require(
        cpa::CRacerHeatController::ClampMinimum(
            8.0f, 5.0f) == 5.0f);
    Require(
        cpa::CRacerHeatController::ClampMinimum(
            0.0f, 5.0f) == 1.0f);

    cpa::nfs::CAIPursuit emptyPursuit{};
    Require(!emptyPursuit.IsValid());
    Require(emptyPursuit.GetTargetSimable() == nullptr);
    Require(
        emptyPursuit.GetStatus() ==
        cpa::nfs::PursuitStatus::Unknown);
    cpa::nfs::CAITarget emptyTarget{};
    Require(!emptyTarget.IsValid());
    Require(emptyTarget.GetSimable() == nullptr);

    void* policeVehicles[2] = {
        reinterpret_cast<void*>(0x1010),
        reinterpret_cast<void*>(0x2020)};
    cpa::nfs::CPoliceVehicleRoster policeRoster(
        policeVehicles, 2, 2);
    Require(policeRoster.IsValid());
    Require(policeRoster.GetCount() == 2);
    Require(policeRoster.Contains(policeVehicles[1]));
    Require(!policeRoster.Contains(
        reinterpret_cast<void*>(0x3030)));

    cpa::nfs::CHudWidgetArray emptyHud{};
    Require(!emptyHud.IsValid());
    Require(!emptyHud.GetPursuitBoard().IsValid());

    cpa::nfs::CSimable emptySimable{};
    Require(!emptySimable.IsValid());
    Require(!emptySimable.GetVehicle().IsValid());
    cpa::nfs::CIVehicle emptyVehicle{};
    Require(!emptyVehicle.IsValid());
    Require(!emptyVehicle.GetAI().IsValid());

    Require(!cpa::nfs::IsTerminalPursuitStatus(
        cpa::nfs::PursuitStatus::InitialChase));
    Require(!cpa::nfs::IsTerminalPursuitStatus(
        cpa::nfs::PursuitStatus::Cooldown));
    Require(cpa::nfs::IsTerminalPursuitStatus(
        cpa::nfs::PursuitStatus::Busted));
    Require(cpa::nfs::IsTerminalPursuitStatus(
        cpa::nfs::PursuitStatus::Evaded));
    Require(cpa::nfs::IsCompletedPursuit(
        cpa::nfs::PursuitStatus::InitialChase, true));
    Require(cpa::nfs::IsCompletedPursuit(
        cpa::nfs::PursuitStatus::Busted, false));
    Require(!cpa::nfs::IsCompletedPursuit(
        cpa::nfs::PursuitStatus::InitialChase, false));

    Require(
        cpa::SettingsLoader::ParseVirtualKey("1", 0) == '1');
    Require(
        cpa::SettingsLoader::ParseVirtualKey("f12", 0) == VK_F12);
    Require(
        cpa::SettingsLoader::ParseVirtualKey(
            "NUMPAD4", 0) == VK_NUMPAD4);
    Require(
        cpa::SettingsLoader::ParseVirtualKey("0x31", 0) == '1');
    Require(
        cpa::SettingsLoader::ParseVirtualKey(
            "CTRL", 0) == VK_CONTROL);
    Require(
        cpa::SettingsLoader::ParseVirtualKey(
            "TAB", 0) == VK_TAB);
    Require(
        cpa::SettingsLoader::ParseVirtualKey(
            "invalid", VK_SPACE) == VK_SPACE);

    Require(cpa::SirenMath::ClampTimeScale(0.0f) == 1.0f);
    Require(cpa::SirenMath::ClampTimeScale(0.01f) == 0.0625f);
    Require(cpa::SirenMath::ClampTimeScale(8.0f) == 4.0f);
    Require(
        cpa::SirenMath::CalculatePitchCents(0, 1.0f) == 0);
    Require(
        cpa::SirenMath::CalculatePitchCents(
            100, 0.5f) == -1100);
    Require(
        cpa::SirenMath::CalculatePitchCents(
            100, 2.0f) == 1300);

    game::SirenMixerControls sirenMixer{};
    sirenMixer.PackedVoiceControls() = 0xA5A55A5Au;
    sirenMixer.PackedAuxiliaryControl() = 0x12347FFFu;
    sirenMixer.SetSirenVolumePercent(100);
    Require(sirenMixer.PackedVoiceControls() == 0x7FFF0000u);
    Require(sirenMixer.PackedAuxiliaryControl() == 0x12340000u);
    Require(sirenMixer.PrimaryVoiceControl() == 0x7FFFu);
    Require(sirenMixer.SecondaryVoiceControl() == 0u);
    Require(sirenMixer.AuxiliaryVoiceControl() == 0u);
    sirenMixer.SetSirenVolumePercent(50);
    Require(sirenMixer.PackedVoiceControls() == 0x40000000u);
    Require(sirenMixer.PrimaryVoiceControl() == 0x4000u);
    sirenMixer.SetMuted();
    Require(sirenMixer.PackedVoiceControls() == 0u);
    Require(sirenMixer.PackedAuxiliaryControl() == 0x12340000u);

    cpa::CPoliceSiren policeSiren{};
    void* const audioContainer =
        reinterpret_cast<void*>(0x450);
    policeSiren.RecordContainer(audioContainer);
    Require(
        policeSiren.HasRecordedContainer(
            audioContainer));
    policeSiren.GetState().m_pPlayerSimable =
        reinterpret_cast<void*>(0x451);
    policeSiren.GetState().m_nLiveState = 1;
    policeSiren.ResetController();
    Require(
        policeSiren.GetState().m_pPlayerSimable ==
        nullptr);
    Require(
        policeSiren.GetState().m_nLiveState == -1);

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

    cpa::PoliceTargetSelector targetSelector{};
    void* const firstTarget =
        reinterpret_cast<void*>(0x900);
    void* const secondTarget =
        reinterpret_cast<void*>(0xA00);
    Require(!targetSelector.ObserveNextKey(false));
    Require(targetSelector.ObserveNextKey(true));
    Require(!targetSelector.ObserveNextKey(true));
    Require(!targetSelector.ObserveNextKey(false));
    Require(targetSelector.RequestSwitch(
        firstTarget, secondTarget, 1234));
    Require(targetSelector.HasRequest());
    Require(!targetSelector.IsInProgress());
    targetSelector.MarkDispatched();
    Require(targetSelector.IsInProgress());
    Require(!targetSelector.CompleteIfMatches(firstTarget));
    Require(targetSelector.CompleteIfMatches(secondTarget));
    Require(!targetSelector.HasRequest());

    cpa::PlayerPursuitAiAdapter pursuitAi{nullptr};
    using PursuitAiPatrolFn =
        void(CPA_THISCALL*)(
            cpa::PlayerPursuitAiAdapter*);
    using PursuitAiSetActiveFn =
        void(CPA_THISCALL*)(
            cpa::PlayerPursuitAiAdapter*, bool);
    using PursuitAiStartFn =
        void(CPA_THISCALL*)(
            cpa::PlayerPursuitAiAdapter*, void*, void*);
    const auto pursuitAiStart =
        reinterpret_cast<PursuitAiStartFn>(
            pursuitAi.vtable[
                static_cast<std::size_t>(
                    cpa::PursuitAiSlot::StartPursuit)]);
    const auto pursuitAiPatrol =
        reinterpret_cast<PursuitAiPatrolFn>(
            pursuitAi.vtable[
                static_cast<std::size_t>(
                    cpa::PursuitAiSlot::StartPatrol)]);
    const auto pursuitAiSetActive =
        reinterpret_cast<PursuitAiSetActiveFn>(
            pursuitAi.vtable[
                static_cast<std::size_t>(
                    cpa::PursuitAiSlot::SetInPursuit)]);
    const auto pursuitAiEnd =
        reinterpret_cast<PursuitAiPatrolFn>(
            pursuitAi.vtable[
                static_cast<std::size_t>(
                    cpa::PursuitAiSlot::EndPursuit)]);
    void* const lockedTarget =
        reinterpret_cast<void*>(0xA000);
    pursuitAiStart(
        &pursuitAi, lockedTarget, nullptr);
    pursuitAi.SetRacePursuitLock(true);
    pursuitAiPatrol(&pursuitAi);
    pursuitAiSetActive(&pursuitAi, false);
    pursuitAiEnd(&pursuitAi);
    Require(pursuitAi.inPursuit);
    Require(pursuitAi.canSeeTarget);
    Require(pursuitAi.pursuitTarget == lockedTarget);
    pursuitAi.SetRacePursuitLock(false);
    pursuitAiEnd(&pursuitAi);
    Require(!pursuitAi.inPursuit);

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

    cpa::CPolicePursuitContinuation continuation{};
    const float racePosition[3] = {
        100.0f, 2.0f, 200.0f};
    continuation.Observe(
        racer, "is300", 2,
        racePosition, true, true);
    Require(continuation.HasObservedTarget());
    Require(continuation.Suspend(
        cpa::EPolicePursuitTransitionReason::
            RaceCompleted,
        4u, 1000u));
    Require(continuation.IsSuspended());
    Require(!continuation.BeginResolve(4u, 1100u));
    Require(continuation.BeginResolve(5u, 1200u));
    Require(continuation.IsResolving());
    const float nearbyPosition[3] = {
        120.0f, 2.0f, 220.0f};
    const float distantPosition[3] = {
        900.0f, 2.0f, 900.0f};
    Require(continuation.Matches(
        racer, "different", distantPosition, 1.0f));
    Require(continuation.Matches(
        otherRacer, "is300", nearbyPosition,
        1000.0f));
    Require(!continuation.Matches(
        otherRacer, "is300", distantPosition,
        1000.0f));
    Require(!continuation.Matches(
        otherRacer, "gto", nearbyPosition,
        1000.0f));
    Require(!continuation.HasResolveTimedOut(
        1300u, 500u));
    Require(continuation.HasResolveTimedOut(
        1800u, 500u));
    Require(continuation.MarkJoinPending(otherRacer));
    Require(continuation.IsJoinPending());
    Require(continuation.IsJoinedTarget(otherRacer));
    continuation.ReturnToResolve();
    Require(continuation.IsResolving());
    continuation.Complete();
    Require(!continuation.IsPending());

    cpa::CPolicePlayerLifecycle lifecycle{};
    cpa::SPolicePlayerFrameContext playerFrame{};
    playerFrame.m_pSimable = player;
    playerFrame.m_pVehicle =
        reinterpret_cast<void*>(0x1100);
    playerFrame.m_bPoliceVehicle = true;
    playerFrame.m_bDrivingSessionActive = true;
    Require(!lifecycle.ShouldRun(playerFrame));

    cpa::SPolicePlayerCoreCapabilities capabilities{};
    capabilities.m_bFindInterface = true;
    capabilities.m_bCopManagerUpdate = true;
    capabilities.m_bCopManagerAddVehicle = true;
    capabilities.m_bHudTick = true;
    lifecycle.SetCoreCapabilities(capabilities);
    Require(lifecycle.IsCoreReady());
    Require(lifecycle.ShouldRun(playerFrame));
    Require(lifecycle.BeginBinding(
        playerFrame.m_pSimable,
        playerFrame.m_pVehicle));
    Require(lifecycle.GetWorldGeneration() == 1u);
    Require(!lifecycle.BeginBinding(
        playerFrame.m_pSimable,
        playerFrame.m_pVehicle));
    lifecycle.EnterPatrol();
    Require(lifecycle.HoldsPoliceRole());
    Require(lifecycle.IsRuntimeActive());
    lifecycle.SetRaceActive(true);
    Require(lifecycle.WasRaceActive());
    lifecycle.EnterPursuit();
    Require(
        lifecycle.GetPhase() ==
        cpa::EPolicePlayerLifecyclePhase::Pursuit);
    lifecycle.Suspend();
    Require(lifecycle.HoldsPoliceRole());
    Require(!lifecycle.IsRuntimeActive());
    Require(!lifecycle.WasRaceActive());
    Require(lifecycle.BeginBinding(
        playerFrame.m_pSimable,
        playerFrame.m_pVehicle));
    Require(lifecycle.GetWorldGeneration() == 2u);
    lifecycle.Detach();
    Require(!lifecycle.HoldsPoliceRole());
    Require(!lifecycle.IsRuntimeActive());

    capabilities.m_bCopManagerAddVehicle = false;
    lifecycle.SetCoreCapabilities(capabilities);
    Require(!lifecycle.IsCoreReady());
    Require(!lifecycle.ShouldRun(playerFrame));

    cpa::PoliceRaceController policeRace{};
    cpa::PoliceRaceRoster roster{};
    roster.opponents = 3;
    void* const event =
        reinterpret_cast<void*>(0x9000);
    auto raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Sprint),
        true, roster,
        cpa::PoliceRacePursuitState::None,
        100u);
    Require(raceUpdate.started);
    Require(policeRace.IsRunning());
    Require(policeRace.OpponentCount() == 3);

    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Sprint),
        true, roster,
        cpa::PoliceRacePursuitState::Busted,
        100u);
    Require(!raceUpdate.detachCompletedPursuit);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Sprint),
        true, roster,
        cpa::PoliceRacePursuitState::Busted,
        3850u);
    Require(raceUpdate.detachCompletedPursuit);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Sprint),
        true, roster,
        cpa::PoliceRacePursuitState::None,
        3900u);

    roster.arrested = 3;
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Sprint),
        true, roster,
        cpa::PoliceRacePursuitState::Busted,
        5000u);
    Require(!raceUpdate.finalizeVictory);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Sprint),
        true, roster,
        cpa::PoliceRacePursuitState::Busted,
        8750u);
    Require(raceUpdate.detachCompletedPursuit);
    Require(raceUpdate.finalizeVictory);
    policeRace.MarkFinalized();
    Require(
        policeRace.Outcome() ==
        cpa::PoliceRaceOutcome::Finalized);

    policeRace.Reset();
    roster = {};
    roster.opponents = 2;
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::Active,
        10000u);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::Cooldown,
        10100u);
    Require(!raceUpdate.finalizeFailure);
    Require(!raceUpdate.detachCompletedPursuit);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::Active,
        10200u);
    Require(!raceUpdate.finalizeFailure);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::Evaded,
        10300u);
    Require(!raceUpdate.finalizeFailure);
    Require(!raceUpdate.detachCompletedPursuit);
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::None,
        14050u);
    Require(!raceUpdate.detachCompletedPursuit);
    Require(!raceUpdate.finalizeFailure);

    policeRace.Reset();
    roster = {};
    roster.opponents = 3;
    roster.escaped = 1;
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::None,
        15000u);
    Require(!raceUpdate.finalizeFailure);
    Require(policeRace.IsRunning());
    roster.arrested = 1;
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::None,
        15100u);
    Require(!raceUpdate.finalizeFailure);
    roster.arrested = 2;
    raceUpdate = policeRace.Synchronize(
        event,
        static_cast<int>(cpa::PoliceRaceMode::Circuit),
        true, roster,
        cpa::PoliceRacePursuitState::None,
        15200u);
    Require(raceUpdate.finalizeFailure);
    Require(!cpa::PoliceRaceController::SupportsMode(2));

    cpa::CPoliceRace raceEntity{};
    void* const secondEvent =
        reinterpret_cast<void*>(0x9100);
    Require(
        raceEntity.AddArrestedOpponent(
            event, otherRacer));
    Require(
        !raceEntity.AddArrestedOpponent(
            event, otherRacer));
    Require(
        raceEntity.IsArrestedOpponent(
            event, otherRacer));
    Require(
        raceEntity.GetArrestedOpponentCount() == 1);
    Require(
        !raceEntity.AddFinishedOpponent(
            event, otherRacer));
    Require(
        raceEntity.AddFinishedOpponent(
            event, racer));
    Require(
        !raceEntity.AddFinishedOpponent(
            event, racer));
    Require(
        raceEntity.IsFinishedOpponent(
            event, racer));
    Require(
        raceEntity.GetFinishedOpponentCount() == 1);
    Require(
        raceEntity.GetFinishedOpponent(0) == racer);
    Require(
        raceEntity.GetFinishedOpponent(1) == nullptr);
    Require(
        raceEntity.AddFinishedOpponent(
            secondEvent, otherRacer));
    Require(
        !raceEntity.IsArrestedOpponent(
            secondEvent, otherRacer));
    Require(
        raceEntity.GetArrestedOpponentCount() == 0);
    Require(
        !raceEntity.IsFinishedOpponent(
            secondEvent, racer));
    Require(
        raceEntity.IsFinishedOpponent(
            secondEvent, otherRacer));
    Require(
        raceEntity.ClassifyPursuit(nullptr) ==
        cpa::PoliceRacePursuitState::None);

    cpa::CPolicePursuitMusic pursuitMusic{};
    cpa::SPolicePursuitMusicContext musicContext{};
    void* const musicOperation =
        reinterpret_cast<void*>(0xB000);
    void* const secondNativePursuit =
        reinterpret_cast<void*>(0xC000);
    musicContext.m_pOperation = musicOperation;
    musicContext.m_pPursuit = nativePursuit;
    musicContext.m_pTarget = racer;
    musicContext.m_bRuntimeActive = true;
    musicContext.m_bJoinPending = true;
    musicContext.m_bRaceOperation = true;
    auto musicUpdate =
        pursuitMusic.Synchronize(musicContext);
    Require(!musicUpdate.m_bAcquire);
    Require(!pursuitMusic.IsAcquired());

    musicContext.m_bJoinPending = false;
    musicContext.m_bPursuitConfirmed = true;
    musicContext.m_bTargetInSight = true;
    musicContext.m_fDistanceToTargetSquared =
        160.0f * 160.0f;
    musicUpdate =
        pursuitMusic.Synchronize(musicContext);
    Require(musicUpdate.m_bAcquire);
    Require(musicUpdate.m_bMaintain);
    Require(musicUpdate.m_bPublish);
    Require(!musicUpdate.m_bRelease);
    Require(musicUpdate.m_bRaceOperation);
    Require(musicUpdate.m_bControlValid);
    Require(
        musicUpdate.m_nControl >= 0 &&
        musicUpdate.m_nControl <= 127);
    Require(pursuitMusic.IsAcquired());
    const int distantControl =
        musicUpdate.m_nControl;

    musicContext.m_fDistanceToTargetSquared =
        20.0f * 20.0f;
    musicContext.m_fArrestProgress = 0.8f;
    musicContext.m_fPoliceSpeed = 45.0f;
    musicContext.m_fTargetSpeed = 20.0f;
    musicUpdate =
        pursuitMusic.Synchronize(musicContext);
    Require(
        musicUpdate.m_nControl > distantControl);

    // A completed target inside a police race retains the MusicFlow lease but
    // must not re-publish the terminal pursuit as active.
    musicContext.m_bPursuitConfirmed = false;
    musicContext.m_bKeepBetweenTargets = true;
    musicUpdate =
        pursuitMusic.Synchronize(musicContext);
    Require(musicUpdate.m_bMaintain);
    Require(!musicUpdate.m_bPublish);
    Require(!musicUpdate.m_bRelease);

    musicContext.m_pPursuit = secondNativePursuit;
    musicContext.m_pTarget = otherRacer;
    musicContext.m_bPursuitConfirmed = true;
    musicUpdate =
        pursuitMusic.Synchronize(musicContext);
    Require(!musicUpdate.m_bAcquire);
    Require(musicUpdate.m_bRebind);
    Require(musicUpdate.m_bPublish);
    Require(
        pursuitMusic.GetPursuit() ==
        secondNativePursuit);

    musicContext.m_bRuntimeActive = false;
    musicUpdate =
        pursuitMusic.Synchronize(musicContext);
    Require(musicUpdate.m_bRelease);
    Require(!pursuitMusic.IsAcquired());

    cpa::CPolicePursuitMusic freeRoamMusic{};
    musicContext = {};
    musicContext.m_pOperation = player;
    musicContext.m_pPursuit = nativePursuit;
    musicContext.m_pTarget = racer;
    musicContext.m_bRuntimeActive = true;
    musicContext.m_bPursuitConfirmed = true;
    musicUpdate =
        freeRoamMusic.Synchronize(musicContext);
    Require(musicUpdate.m_bAcquire);
    musicContext.m_bPursuitConfirmed = false;
    musicUpdate =
        freeRoamMusic.Synchronize(musicContext);
    Require(musicUpdate.m_bRelease);
    return 0;
}
