#pragma once

#include <cstddef>
#include <cstdint>

namespace game {

// Preferred-image addresses for the supported speed.exe build. Callers must
// pass these through GameMemory::Rebase() before dereferencing them.
namespace address {
inline constexpr std::uintptr_t PreferredImageBase = 0x00400000u;

namespace function {
inline constexpr std::uintptr_t SetAiCopPursuitGoal = 0x0042AB80u;
inline constexpr std::uintptr_t AcquirePursuitTarget = 0x00423860u;
inline constexpr std::uintptr_t ClearPursuitTarget = 0x00409E60u;
inline constexpr std::uintptr_t FindInterface = 0x005D59F0u;
inline constexpr std::uintptr_t GetAttachableInterfaceHandle = 0x00402820u;
inline constexpr std::uintptr_t GetPursuitAiInterfaceHandle = 0x004038E0u;
inline constexpr std::uintptr_t GetPerpetratorInterfaceHandle = 0x004037E0u;
inline constexpr std::uintptr_t GetVehicleInterfaceHandle = 0x004040E0u;
// AIPerpVehicle's target-specific heat setter. Prefer invoking it through
// IPerpetrator slot 2; the address is retained for executable-profile
// verification and SDK documentation.
inline constexpr std::uintptr_t SetPerpetratorHeat = 0x00409060u;
// Reads the MaxHeatLevel attribute from a RaceParameters object.
inline constexpr std::uintptr_t GetRaceMaximumHeatLevel = 0x005FC2C0u;
// IRacerBustState. ReworkExtras uses this interface to query whether an AI
// racer is ready to be arrested and to commit the arrest.
inline constexpr std::uintptr_t GetRacerBustStateInterfaceHandle =
    0x00405000u;
inline constexpr std::uintptr_t ConstructAiTarget = 0x00418000u;
inline constexpr std::uintptr_t DestroyAiTarget = 0x00418070u;
inline constexpr std::uintptr_t GetPlayerGameElement = 0x00612370u;
inline constexpr std::uintptr_t GetRacerGameElement = 0x0060DB60u;
inline constexpr std::uintptr_t GetRaceType = 0x005FAA20u;
// Standard race-completion entry used by checkpoint/lap scripts for both
// player and AI participants. Police Sprint/Circuit defers the PlayerCar call
// until the arrest objective has resolved, then re-enters this exact path so
// timing, results, rewards and post-race flow remain native.
inline constexpr std::uintptr_t NotifyRaceFinished = 0x006119F0u;
// Queues EShowRaceOverMessage for the first local player. This is only the
// transient placement message; it does not open the post-race frontend.
inline constexpr std::uintptr_t ShowRaceOverMessage = 0x006120C0u;
// The game's frame-event arena allocator. Native event producers allocate
// their variable-sized E* messages here before invoking the event
// constructor.
inline constexpr std::uintptr_t AllocateEvent = 0x00627400u;
// EShowResults constructor. Result type zero selects PostRace_Results.fng;
// type one selects PostRace_Pursuit.fng.
inline constexpr std::uintptr_t ConstructShowResultsEvent =
    0x00642140u;
inline constexpr std::uintptr_t HudWidgetArrayTick = 0x0058CA30u;
inline constexpr std::uintptr_t HudMinimapTick = 0x0059DB50u;
inline constexpr std::uintptr_t SetUiObjectColor = 0x005157E0u;
inline constexpr std::uintptr_t BuildStringHash = 0x005CC240u;
inline constexpr std::uintptr_t BuildVehicleAudioSnapshot = 0x006E9E40u;
inline constexpr std::uintptr_t BindCarSfxSiren = 0x004DEE80u;
inline constexpr std::uintptr_t UpdateCarSfxSiren = 0x004F03A0u;
inline constexpr std::uintptr_t CreateCarSfxSiren = 0x004F8750u;
inline constexpr std::uintptr_t InitializeCarSfxContainer = 0x004F4AC0u;
inline constexpr std::uintptr_t AssignDefaultCarSfxMixers = 0x004D9010u;
inline constexpr std::uintptr_t SetSoundControlFlag = 0x004B9080u;
inline constexpr std::uintptr_t EnableTrackBarriers = 0x005E3020u;
inline constexpr std::uintptr_t DisableTrackBarriers = 0x005E3030u;
inline constexpr std::uintptr_t GenericMessageRequest = 0x00568030u;
// Persistent FEng text primitives. Unlike GenericMessageRequest these update
// a text node directly and do not start an animation or assign an expiry.
inline constexpr std::uintptr_t FEngSetFormattedText = 0x005253B0u;
inline constexpr std::uintptr_t FEngSetNamedFormattedText = 0x005252D0u;
inline constexpr std::uintptr_t FEngShowObject = 0x00514CC0u;
inline constexpr std::uintptr_t FEngHideObject = 0x00514C70u;
inline constexpr std::uintptr_t FEngSetObjectCenter = 0x00525050u;
inline constexpr std::uintptr_t FEngLoadPackage = 0x00516990u;
inline constexpr std::uintptr_t FEngIsPackageLoaded = 0x00516B50u;
inline constexpr std::uintptr_t FEngFindTextObject = 0x005251E0u;
inline constexpr std::uintptr_t ScriptSpawnCop = 0x0060A670u;
// Called by the AICopManager task after its maintenance passes.
inline constexpr std::uintptr_t UpdateCopManager = 0x0043E8D0u;
// Sim::IActivity thunks used by the SoundAI instance owned by AICopManager.
// Call these through the SoundAI IActivity vtable, never as raw free
// functions: their this pointer is the secondary IActivity interface.
inline constexpr std::uintptr_t SoundAiActivityAttach = 0x00402900u;
inline constexpr std::uintptr_t SoundAiActivityDetach = 0x00406610u;
// Speech::SoundAI native radio pipeline. AddNewCop creates the EAXCop voice
// actor without transferring vehicle ownership to AICopManager. SyncPursuit
// selects the pursuit consumed by dispatch and the police conversation flows.
inline constexpr std::uintptr_t SoundAiAddNewCop = 0x0071FA90u;
inline constexpr std::uintptr_t SoundAiRemoveCop = 0x007159D0u;
inline constexpr std::uintptr_t SoundAiSyncPursuit = 0x00704E70u;
// Native MPerpBusted handler for an AI-controlled offender. Unlike the local
// player handler, it asks an active EAXCop to report the arrest over radio.
inline constexpr std::uintptr_t SoundAiMessageAiPerpBusted =
    0x0070AD10u;
// EAXCop's initial pursuit report. The stock strategy flow invokes this
// through virtual slot +0x80 after selecting an active AI-owned unit.
// PlayerCar's sound-only EAXCop is intentionally outside that roster, so the
// police-player bridge invokes the same virtual method once after promotion.
inline constexpr std::uintptr_t EaxCopReportPursuitStart =
    0x00717DC0u;
// EAXCop::Setup_Bullhorn. Stock SoundAI calls this through virtual slot
// +0x12C when an active police unit requests the suspect to stop. It queues
// the dedicated Setup_Bullhorn speech event and does not advance the
// dispatcher conversation flow.
inline constexpr std::uintptr_t EaxCopSetupBullhorn =
    0x00718DF0u;
// EAXCop::Setup_AttmptVehStp. Unlike the generic bullhorn setup cue, this
// virtual queues the actual "pull over/stop the vehicle" loudspeaker line.
inline constexpr std::uintptr_t EaxCopAttemptVehicleStop =
    0x00719360u;
// Stock EAXCop responses to observations produced by the pursued vehicle.
// PlayerCar's sound-only police actor is not driven by AICopCar's observation
// task, so the police-player bridge invokes these exact virtuals after its
// own target-kinematics classifier recognizes the corresponding maneuver.
inline constexpr std::uintptr_t EaxCopReportSuspectUTurn =
    0x00718FF0u;
inline constexpr std::uintptr_t EaxCopReportSuspectBehaviour =
    0x00719060u;
inline constexpr std::uintptr_t EaxCopReportSuspectBrake =
    0x007199D0u;
// Activates the selected EAXCop and assigns it as the primary pursuit unit.
// The stock StrategyFlow requires this before asking an inactive unit to
// submit its initial pursuit report.
inline constexpr std::uintptr_t SoundAiMakeLeader =
    0x00713310u;
// StrategyFlow's native task body. Stage zero performs the complete initial
// exchange: unit report, dispatcher acknowledgement, vehicle description,
// then advances the flow so the report cannot be replayed as a later
// infraction.
inline constexpr std::uintptr_t SoundAiStrategyFlowUpdate =
    0x00719CC0u;
// Native MusicFlow mode transitions. TryStartPursuitMusic is the gameplay
// controller's complete transition: it validates the current audio state,
// clears the previous EA Trax/race event, then invokes MusicFlow's
// StartInteractive virtual. Calling StartInteractive directly leaves the old
// event latched and can put MusicFlow into a silent mode 1.
inline constexpr std::uintptr_t MusicFlowTryStartPursuitMusic =
    0x004E7500u;
// StopInteractive releases only mode 1 and lets the gameplay music controller
// choose the next appropriate mode.
inline constexpr std::uintptr_t MusicFlowStopInteractive =
    0x004DF0B0u;
inline constexpr std::uintptr_t MusicFlowStartLicensed =
    0x004DF110u;
inline constexpr std::uintptr_t MusicFlowStartInteractive =
    0x004DF1C0u;
// MusicFlow's native "Control" message receiver. The stock SoundAI pursuit
// activity publishes a normalized 0..127 value through this receiver every
// frame. Police-player mode supplies the same signal with the AI racer as
// the perpetrator and PlayerCar as the pursuing unit.
inline constexpr std::uintptr_t MusicFlowSetControl =
    0x004DFB80u;
// GRaceStatus::SetActivelyRacing. Completing a police objective does not
// pass PlayerCar through the normal finish-line trigger, so the objective
// controller invokes this stock setter after publishing every racer result.
inline constexpr std::uintptr_t RaceStatusSetActivelyRacing =
    0x00604050u;
// IPursuit::ShouldTerminate. AICopManager calls this before pursuit
// maintenance and destroys the pursuit when it returns true.
inline constexpr std::uintptr_t ShouldTerminatePursuit = 0x0040ADC0u;
// IPursuit::GetCopCount. The stock implementation reads the number of
// AICopCar participants accepted by AIPursuit.
inline constexpr std::uintptr_t GetPursuitCopCount = 0x00433C90u;
// IPursuit::CanShowBusted. In the original player-as-racer flow its result is
// consumed by local-player HUD/control code.
inline constexpr std::uintptr_t CanShowPursuitBusted = 0x00433BE0u;
// HudPursuitBoard model setters used by the stock HUD dispatcher.
inline constexpr std::uintptr_t SetPursuitBoardVisible = 0x00568C80u;
inline constexpr std::uintptr_t SetPursuitBoardArrestProgress =
    0x00595A40u;
inline constexpr std::uintptr_t SetPursuitBoardUnitCount = 0x00568D60u;
}  // namespace function

namespace callsite {
inline constexpr std::uintptr_t BuildVehicleAudioSnapshot = 0x004B166Fu;
// HudWidgetArray constructor -> FEngLoadPackage. The selected package name is
// HUD_SingleRace.fng for ordinary Sprint/Circuit gameplay.
inline constexpr std::uintptr_t HudPackageLoad = 0x005A6754u;
// SoundAI::UpdateStateMachines -> SoundAI::SyncPursuit.
inline constexpr std::uintptr_t SoundAiSyncPursuit = 0x00720887u;
// Internal AICopManager::Update call to AIPursuit::AddVehicle. This is a
// hook site inside UpdateCopManager, not a standalone function entry.
inline constexpr std::uintptr_t CopManagerAddVehicle = 0x0043EE8Fu;
}  // namespace callsite

namespace global {
inline constexpr std::uintptr_t RaceStatus = 0x0091E000u;
inline constexpr std::uintptr_t CopManager = 0x0090D5F4u;
inline constexpr std::uintptr_t ActiveVehicleAudioComponents = 0x00913E74u;
inline constexpr std::uintptr_t ActiveVehicleAudioComponentCount =
    0x00913E7Cu;
inline constexpr std::uintptr_t AudioManager = 0x00911FA8u;
inline constexpr std::uintptr_t SoundControlFlags = 0x00911FE8u;
// The pair copied into components by AssignDefaultCarSfxMixers.
inline constexpr std::uintptr_t DefaultCarSfxPrimaryMixer = 0x00914380u;
inline constexpr std::uintptr_t DefaultCarSfxActiveMixer = 0x009143C0u;
inline constexpr std::uintptr_t SimulationClock = 0x009885E0u;
// FEng manager wrapper used by layered gameplay packages.
inline constexpr std::uintptr_t FEngManager = 0x0091CADCu;
// Speech::SoundAI* used by EAXCop report methods.
inline constexpr std::uintptr_t SoundAi = 0x00993CC8u;
}  // namespace global

namespace vtable {
inline constexpr std::uintptr_t HudWidgetArray = 0x008A2538u;
inline constexpr std::uintptr_t HudMinimap = 0x008A2040u;
inline constexpr std::uintptr_t HudPursuitBoard = 0x008A2468u;
inline constexpr std::uintptr_t HudPursuitBoardInterface = 0x008A2428u;
inline constexpr std::uintptr_t PlayerVehicle = 0x008AC06Cu;
inline constexpr std::uintptr_t CopVehicle = 0x008AC0B4u;
inline constexpr std::uintptr_t AiVehicle = 0x008AC0FCu;
inline constexpr std::uintptr_t CarSfxSiren = 0x00899954u;
// AICopCar is a multiple-inheritance object. VehicleAI() returns its
// secondary AIVehicle interface at object +0x4C, not the primary object.
inline constexpr std::uintptr_t AiCopCarPrimary = 0x00892560u;
inline constexpr std::uintptr_t AiCopCarVehicleInterface = 0x00892480u;
inline constexpr std::uintptr_t AiHelicopter = 0x008920D8u;
inline constexpr std::uintptr_t CopManager = 0x00891978u;
// SoundAI +0x2C, returned by the activity factory and stored in
// AICopManager::mSpeech.
inline constexpr std::uintptr_t SoundAiActivity = 0x008B24C8u;
inline constexpr std::uintptr_t SoundAi = 0x008B24E4u;
inline constexpr std::uintptr_t EaxCop = 0x008B1FA0u;
inline constexpr std::uintptr_t EaxDispatch = 0x008B1E18u;
inline constexpr std::uintptr_t StrategyFlow = 0x008B1EE0u;
inline constexpr std::uintptr_t MusicFlow = 0x00899B80u;
inline constexpr std::uintptr_t PursuitInterface = 0x00892770u;
inline constexpr std::uintptr_t RacerBustStateInterface = 0x008AD324u;
inline constexpr std::uintptr_t LeaderBoard = 0x008A237Cu;
inline constexpr std::uintptr_t GenericMessage = 0x008A209Cu;
inline constexpr std::uintptr_t GenericMessageInterface = 0x008A2088u;
inline constexpr std::uintptr_t BustedMeter = 0x008A2484u;
inline constexpr std::uintptr_t BustedMeterInterface = 0x008A248Cu;
inline constexpr std::uintptr_t GetAwayMeter = 0x008A1EE8u;
inline constexpr std::uintptr_t GetAwayMeterInterface = 0x008A1EE0u;
}  // namespace vtable
}  // namespace address

namespace slot {
inline constexpr std::size_t VehicleAi = 43;
inline constexpr std::size_t VehicleAbsoluteSpeed = 38;
inline constexpr std::size_t VehicleGlareOn = 40;
inline constexpr std::size_t VehicleGlareOff = 41;
inline constexpr std::size_t VehicleComputeHeading = 46;
// GetAIVehiclePtr returns the secondary IVehicleAI interface. Its vtable
// begins at AIVehicle + 0x4C, where GetPursuit is interface slot 40.
inline constexpr std::size_t VehiclePursuit = 40;
inline constexpr std::size_t PerpetratorGetHeat = 1;
inline constexpr std::size_t PerpetratorSetHeat = 2;
inline constexpr std::size_t PerpetratorEscalationProfile = 3;
inline constexpr std::size_t PerpetratorLevelProfile = 4;
inline constexpr std::size_t PerpetratorSupportProfile = 5;
inline constexpr std::size_t PursuitTarget = 2;
inline constexpr std::size_t PursuitCopCount = 3;
inline constexpr std::size_t PursuitCooldownSecondsRemaining = 7;
// Value consumed by HudPursuitBoard's UNITS display. It is distinct from
// GetCopCount: stock code derives it from dispatch totals and removals.
inline constexpr std::size_t PursuitHudUnitCount = 52;
inline constexpr std::size_t PursuitPerpInSight = 10;
inline constexpr std::size_t PursuitShouldTerminate = 28;
inline constexpr std::size_t PursuitIsPerpBusted = 29;
inline constexpr std::size_t PursuitArrestProgress = 24;
inline constexpr std::size_t PursuitCanShowBusted = 25;
inline constexpr std::size_t PursuitAddVehicle = 30;
inline constexpr std::size_t PursuitRemoveVehicle = 31;
// IPursuit::GetStatus (0x433B60) reads AIPursuit +0x218.
inline constexpr std::size_t PursuitStatus = 69;
// These are the exact calls made by the stock race-completion path before it
// assigns AIGoalStopShort to an AI racer's IPursuitAI interface.
inline constexpr std::size_t SimableSetAiFlags = 41;
inline constexpr std::size_t PursuitAiCommitGoal = 7;
inline constexpr std::size_t PursuitAiSetInPositionGoal = 18;
inline constexpr std::size_t RacerBustStateReset = 4;
inline constexpr std::size_t RacerBustStateReady = 6;
inline constexpr std::size_t RacerBustStateCommit = 7;
inline constexpr std::size_t PursuitBoardVisible = 1;
inline constexpr std::size_t PursuitBoardArrestProgress = 4;
inline constexpr std::size_t PursuitBoardUnitCount = 10;
inline constexpr std::size_t CarSfxBind = 5;
inline constexpr std::size_t LegacyGetTarget = 0x64u / sizeof(void*);
inline constexpr std::size_t AiVehicle = 2;
inline constexpr std::size_t ActivityAttach = 2;
inline constexpr std::size_t ActivityDetach = 3;
inline constexpr std::size_t EaxCopReportPursuitStart =
    0x80u / sizeof(void*);
inline constexpr std::size_t EaxCopSetupBullhorn =
    0x12Cu / sizeof(void*);
inline constexpr std::size_t EaxCopAttemptVehicleStop =
    0x204u / sizeof(void*);
inline constexpr std::size_t EaxCopReportSuspectUTurn =
    0xCCu / sizeof(void*);
inline constexpr std::size_t EaxCopReportSuspectBehaviour =
    0x13Cu / sizeof(void*);
inline constexpr std::size_t EaxCopReportSuspectBrake =
    0x140u / sizeof(void*);
}  // namespace slot

namespace layout {
inline constexpr std::size_t RaceInfo = 0x18u;
inline constexpr std::size_t RaceInfoStride = 0x194u;
inline constexpr std::size_t RaceCount = 0x1958u;
// GRaceStatus::mIsLoading. World transitions set this before mPlayMode or
// PlayerCar change, so police-player activities must stop publishing native
// pursuit and SoundAI state as soon as this byte becomes non-zero.
inline constexpr std::size_t RaceIsLoading = 0x195Cu;
inline constexpr std::size_t RacePlayMode = 0x1960u;
inline constexpr std::size_t RaceContext = 0x1964u;
inline constexpr std::size_t RaceParameters = 0x1968u;
// Set by GRaceStatus::StartRaceTimer (speed.exe 0x5FDFF0) only when the
// pre-race NIS/countdown has handed control to the live race.  mPlayMode and
// mActivelyRacing become true earlier, while skipping the NIS can still tear
// down and recreate vehicle activities.
inline constexpr std::size_t RaceTimerRunning = 0x1978u;
inline constexpr std::size_t RaceActivelyRacing = 0x198Au;
inline constexpr std::size_t RacerSimable = 0x00u;
inline constexpr std::size_t RacerRanking = 0x10u;
inline constexpr std::size_t RacerPercentComplete = 0x18u;
inline constexpr std::size_t RacerKnockedOut = 0x1Cu;
inline constexpr std::size_t RacerTotalled = 0x1Du;
inline constexpr std::size_t RacerEngineBlown = 0x1Eu;
inline constexpr std::size_t RacerBusted = 0x1Fu;
inline constexpr std::size_t RacerChallengeComplete = 0x20u;
inline constexpr std::size_t RacerFinished = 0x21u;
inline constexpr std::size_t RacerDidNotFinish = 0x190u;
inline constexpr std::size_t PursuitTargetSimable = 0x1Cu;
inline constexpr std::size_t PursuitTargetActive = 0x2Cu;
// Number of police units accepted by native AIPursuit bookkeeping.
inline constexpr std::size_t PursuitNativePoliceCount = 0x20u;
// The live AIPursuit constructor installs IPursuit at object +0x48. These
// fields are therefore expressed relative to the secondary IPursuit
// interface, matching the native virtual accessors in speed.exe.
inline constexpr std::size_t PursuitIsPerpBusted = 0xE8u;
inline constexpr std::size_t PursuitIsBailed = 0xE9u;
inline constexpr std::size_t PursuitPerpInSight = 0x114u;
// AIPursuit's IVehicle vector is embedded at IPursuit + 0x8C; its logical
// element count is the dword at +0x98.
inline constexpr std::size_t PursuitVehicleCount = 0x98u;
inline constexpr std::size_t PursuitCooldownSecondsRemaining = 0xFCu;
inline constexpr std::size_t PursuitState = 0x218u;
inline constexpr std::size_t PursuitStateTimer = 0x21Cu;
// AICopManager::mPursuitRequestVehicle. The stock visual-detection path
// writes an IVehicle here and OnTask consumes it to create/join a pursuit.
inline constexpr std::size_t CopManagerPursuitRequestVehicle = 0xC0u;
inline constexpr std::size_t CopManagerNoNewPursuitsOrCops = 0xB4u;
// Native police IVehicle roster. Update() walks this vector before pursuit
// requests; vehicles absent here cannot become maintained police units.
inline constexpr std::size_t CopManagerPoliceRoster = 0xC4u;
inline constexpr std::size_t CopManagerPoliceRosterData = 0xC8u;
inline constexpr std::size_t CopManagerPoliceRosterCapacity = 0xCCu;
inline constexpr std::size_t CopManagerPoliceRosterCount = 0xD0u;
// Sim::IActivity* AICopManager::mSpeech. This points at SoundAI's secondary
// IActivity interface, not at the primary SoundAI object.
inline constexpr std::size_t CopManagerSpeechActivity = 0x140u;
// The supported executable is eight bytes smaller than the public SDK
// SoundAI layout: mProcessObservations and mFlags are absent. These offsets
// were verified against the constructor at 0x7200C0 and the live instance.
inline constexpr std::size_t SoundAiActivityInterface = 0x2Cu;
inline constexpr std::size_t SoundAiActorMap = 0x58u;
inline constexpr std::size_t SoundAiActorMapBegin = 0x5Cu;
inline constexpr std::size_t SoundAiActorMapEnd = 0x60u;
inline constexpr std::size_t SoundAiActorMapCapacity = 0x64u;
inline constexpr std::size_t SoundAiFlags = 0x54u;
// EAXCop* most recently created by SoundAI::AddNewCop. The actor map is
// keyed by a native 32-bit unit identifier, not by an HSIMABLE pointer.
inline constexpr std::size_t SoundAiLatestCop = 0x100u;
inline constexpr std::size_t SoundAiDispatch = 0xD8u;
inline constexpr std::size_t SoundAiLeader = 0xDCu;
inline constexpr std::size_t SoundAiPursuit = 0x130u;
inline constexpr std::size_t SoundAiAiPursuit = 0x134u;
inline constexpr std::size_t SoundAiFocus = 0x138u;
inline constexpr std::size_t SoundAiPursuitState = 0x1D4u;
inline constexpr std::uint32_t SoundAiFlagBusted = 0x80u;
inline constexpr int SoundAiFocusPursuit = 1;
inline constexpr int SoundAiFocusStrategy = 2;
inline constexpr int SoundAiFocusAnytime = 5;
inline constexpr int SoundAiFocusLost = 666;
inline constexpr int SoundAiFocusTerminal = 999;
inline constexpr int SoundAiPursuitStateActive = 0;
inline constexpr int SoundAiPursuitStateInactive = 2;
inline constexpr std::size_t SoundAiStrategyFlow = 0x200u;
inline constexpr std::size_t StrategyFlowStage = 0x0Cu;
inline constexpr std::size_t MusicFlowFlags = 0x114u;
inline constexpr std::size_t MusicFlowCurrentSlot = 0x13Cu;
inline constexpr std::size_t MusicFlowCurrentEvent = 0x128u;
inline constexpr std::size_t MusicFlowPreviousEvent = 0x12Cu;
inline constexpr std::size_t MusicFlowTrack = 0x144u;
inline constexpr std::size_t MusicFlowMode = 0x148u;
inline constexpr std::size_t MusicFlowSlotStride = 0x74u;
inline constexpr std::size_t MusicFlowSlotState = 0x60u;
// AudioManager owns a secondary gameplay-music context at +0x24. Its +0x28
// counter gates both TryStartPursuitMusic and the mode-1 MusicFlow update.
// Closed races normally publish zero because their EA Trax operation owns
// the score; a police race leases one reference while its pursuit is active.
inline constexpr std::size_t AudioManagerMusicContext = 0x24u;
inline constexpr std::size_t AudioManagerPursuitScoreReferences = 0x28u;
inline constexpr int MusicFlowModeStopped = 0;
inline constexpr int MusicFlowModeInteractive = 1;
inline constexpr int MusicFlowModeLicensed = 2;
inline constexpr int MusicFlowSlotPlaying = 2;
inline constexpr int MusicFlowSlotFading = 5;
inline constexpr int MusicFlowSlotCrossfading = 6;
// Shared EAX voice-actor base stores its current tactical speech state here.
inline constexpr std::size_t EaxCopState = 0x0Cu;
// VehicleAI() returns AICopCar's secondary AIVehicle interface at primary
// +0x4C. Its IPursuitAI interface is another 0x70C bytes after that.
inline constexpr std::size_t AiCopPursuitInterfaceDelta = 0x70Cu;
// AIVehicle::mPursuit. IVehicleAI::GetPursuit (slot 40, 0x431D70)
// returns this field for PlayerCar, AICopCar and AI racers alike.
inline constexpr std::size_t VehicleAiPursuit = 0x70u;
inline constexpr std::size_t HudGenericMessage = 0x2F0u;
inline constexpr std::size_t HudLeaderBoard = 0x2FCu;
inline constexpr std::size_t HudPursuitBoard = 0x300u;
inline constexpr std::size_t HudBustedMeter = 0x308u;
inline constexpr std::size_t HudGetAwayMeter = 0x324u;
inline constexpr std::size_t HudWidgetPointerExtent =
    HudGetAwayMeter + sizeof(void*);
inline constexpr std::size_t HudInterface = 0x30u;
// CHudGenericMessage owns two FEText nodes. The second line is normally idle
// unless an event supplies an icon/display-key pair, making it the least
// invasive stock anchor for the police target panel.
inline constexpr std::size_t GenericMessageSecondLine = 0x40u;
inline constexpr std::size_t FEObjectType = 0x18u;
inline constexpr std::size_t FEObjectFlags = 0x1Cu;
inline constexpr std::size_t FEObjectRenderState = 0x2Cu;
inline constexpr std::size_t FERenderStateCenterX = 0x1Cu;
inline constexpr std::size_t FERenderStateCenterY = 0x20u;
inline constexpr std::size_t FERenderStateScaleX = 0x38u;
inline constexpr std::size_t FERenderStateScaleY = 0x3Cu;
inline constexpr std::uint32_t FEObjectHidden = 0x00000001u;
inline constexpr int FEObjectTypeText = 2;
inline constexpr std::size_t HudPursuitBoardVisible = 0x38u;
// HudPursuitBoard model fields. ArrestProgress is a normalized float and
// must never receive a unit count; UnitCount is a separate integer field.
inline constexpr std::size_t HudPursuitBoardArrestProgress = 0x40u;
inline constexpr std::size_t HudPursuitBoardUnitCount = 0x58u;
// IRacerBustState's capture progress. ReworkExtras checks Ready() and then
// calls Commit(); native AIPursuit does not populate this field for the
// police-player flow, so it must be synchronized when AIPursuit says Busted.
inline constexpr std::size_t RacerBustStateProgress = 0x3Cu;
inline constexpr std::size_t LeaderBoardTextNodes = 0x244u;
inline constexpr std::size_t LeaderBoardRowCount = 4u;
// HudMinimap resolves PLAYERCARINDICATOR and PLAYERCARINDICATOR2 into these
// two UI-object pointers during construction.
inline constexpr std::size_t HudMinimapColorCycle = 0xC0u;
inline constexpr std::size_t HudMinimapPlayerMarker = 0x90u;
inline constexpr std::size_t HudMinimapPlayerMarkerOverlay = 0x94u;
}  // namespace layout

namespace sound_control_flag {
inline constexpr std::uint32_t PauseMenu = 0x02u;
}  // namespace sound_control_flag

template <typename T>
T& Field(void* object, std::size_t offset) {
    return *reinterpret_cast<T*>(
        static_cast<std::uint8_t*>(object) + offset);
}

template <typename T>
const T& Field(const void* object, std::size_t offset) {
    return *reinterpret_cast<const T*>(
        static_cast<const std::uint8_t*>(object) + offset);
}

class PhysicsVehicle {
public:
    static constexpr std::size_t MinimumReadableSize = 0x38u;

    void*& Simable() { return Field<void*>(this, 0x34u); }
    void* Simable() const { return Field<void*>(this, 0x34u); }
};

class SimulationClock {
public:
    static constexpr std::size_t MinimumReadableSize = 0x28u;

    float FrameSeconds() const {
        return Field<float>(this, 0x18u);
    }
    float ScaledFrameSeconds() const {
        return Field<float>(this, 0x1Cu);
    }
    float TimeScale() const {
        return Field<float>(this, 0x24u);
    }
};

class VehicleAudioState {
public:
    static constexpr std::size_t MinimumReadableSize = 0x22Eu;

    int& SirenMode() { return Field<int>(this, 0x1F4u); }
    int SirenMode() const { return Field<int>(this, 0x1F4u); }
    int Type() const { return Field<int>(this, 0x228u); }
    std::uint8_t Enabled() const { return Field<std::uint8_t>(this, 0x22Du); }
};

class VehicleAudioSnapshot {
public:
    static constexpr std::size_t MinimumReadableSize = 0x30u;

    // Written by the native vehicle update at 0x0069467F and later copied
    // into VehicleAudioState::SirenMode by the frame commit at 0x004B181F.
    int& SirenMode() { return Field<int>(this, 0x2Cu); }
    int SirenMode() const { return Field<int>(this, 0x2Cu); }
};

class ActiveVehicleAudioComponent {
public:
    static constexpr std::size_t MinimumReadableSize = 0x18u;

    PhysicsVehicle* Vehicle() const {
        return Field<PhysicsVehicle*>(this, 0x08u);
    }
    VehicleAudioState* State() const {
        return Field<VehicleAudioState*>(this, 0x14u);
    }
};

class CarSfxContext {
public:
    int OwnerType() const { return Field<int>(this, 0x0Cu); }
};

class CarSfxComponent {
public:
    void*& Next() { return Field<void*>(this, 0x04u); }
    void* Next() const { return Field<void*>(this, 0x04u); }
    std::uint32_t& Key() { return Field<std::uint32_t>(this, 0x20u); }
    std::uint32_t Key() const { return Field<std::uint32_t>(this, 0x20u); }
};

// The 0x40-byte control block consumed by CARSFX_Siren::UpdateSound.
//
// These fields are control inputs, not AudioVoice output levels. In the
// supported executable UpdateSound maps them as follows:
//   word 0 high -> AudioVoice +0x04
//   word 0 low  -> AudioVoice +0x0C (when the AudioManager gate is enabled)
//   word 1 high -> pitch conversion -> AudioVoice +0x08
//   word 2 low  -> AudioVoice +0x24
// Spatial attenuation at AudioVoice +0x10 is calculated independently.
class SirenMixerControls {
public:
    static constexpr std::size_t Size = 0x40u;

    std::uint32_t& PackedVoiceControls() { return words_[0]; }
    std::uint32_t& PackedPitchControl() { return words_[1]; }
    std::uint32_t& PackedAuxiliaryControl() { return words_[2]; }

    const std::uint32_t& PackedVoiceControls() const { return words_[0]; }
    const std::uint32_t& PackedPitchControl() const { return words_[1]; }
    const std::uint32_t& PackedAuxiliaryControl() const {
        return words_[2];
    }

    std::uint16_t PrimaryVoiceControl() const {
        return static_cast<std::uint16_t>(
            (PackedVoiceControls() >> 16u) & 0x7FFFu);
    }
    std::uint16_t SecondaryVoiceControl() const {
        return static_cast<std::uint16_t>(
            PackedVoiceControls() & 0xFFFFu);
    }
    std::uint16_t AuxiliaryVoiceControl() const {
        return static_cast<std::uint16_t>(
            PackedAuxiliaryControl() & 0x7FFFu);
    }

    int PitchCents() const {
        return static_cast<std::int16_t>(
            PackedPitchControl() >> 16u);
    }
    void SetPitchCents(int cents) {
        if (cents < INT16_MIN) cents = INT16_MIN;
        if (cents > INT16_MAX) cents = INT16_MAX;
        const auto encoded = static_cast<std::uint16_t>(
            static_cast<std::int16_t>(cents));
        PackedPitchControl() =
            (PackedPitchControl() & 0x0000FFFFu) |
            (static_cast<std::uint32_t>(encoded) << 16u);
    }
    void SetSirenVolumePercent(int percent) {
        if (percent < 0) percent = 0;
        if (percent > 100) percent = 100;

        // PlayerCar receives the default CARSFX fallback mixer. Disassembly
        // proves that the high half of word 0 feeds AudioVoice +0x04. The
        // previously loaded lower-only build left that control at zero and
        // produced no audible player siren. Drive this one control and keep
        // the other two voice controls clear; their content semantics are not
        // inferred from the SIREN/SIREN_BED input names.
        const auto control = static_cast<std::uint32_t>(
            (0x7FFFu * static_cast<unsigned>(percent) + 50u) /
            100u);
        PackedVoiceControls() = control << 16u;
        PackedAuxiliaryControl() &= 0xFFFF8000u;
    }
    void SetMuted() {
        PackedVoiceControls() = 0;
        PackedAuxiliaryControl() &= 0xFFFF8000u;
    }

private:
    std::uint32_t words_[Size / sizeof(std::uint32_t)]{};
};

static_assert(
    sizeof(SirenMixerControls) == SirenMixerControls::Size);

class AudioVoice {
public:
    static constexpr std::size_t Size = 0x28u;

    void* Handle() const { return Field<void*>(this, 0x00u); }
    std::uint32_t PrimaryControl() const {
        return Field<std::uint32_t>(this, 0x04u);
    }
    std::int32_t Pitch() const {
        return Field<std::int32_t>(this, 0x08u);
    }
    std::uint32_t SecondaryControl() const {
        return Field<std::uint32_t>(this, 0x0Cu);
    }
    std::uint32_t DistanceAttenuation() const {
        return Field<std::uint32_t>(this, 0x10u);
    }
    int SirenMode() const { return Field<int>(this, 0x14u); }
    std::uint32_t EventId() const {
        return Field<std::uint32_t>(this, 0x18u);
    }
    std::uint32_t ReferenceLevel() const {
        return Field<std::uint32_t>(this, 0x20u);
    }
    std::uint32_t AuxiliaryControl() const {
        return Field<std::uint32_t>(this, 0x24u);
    }
};

class CarSfxContainer;

class CarSfxSiren : public CarSfxComponent {
public:
    static constexpr std::size_t Size = 0x40u;
    static constexpr int ComponentBit = 17;

    std::uint8_t& Active() { return Field<std::uint8_t>(this, 0x08u); }
    std::uint8_t Active() const {
        return Field<std::uint8_t>(this, 0x08u);
    }
    SirenMixerControls*& PrimaryMixer() {
        return Field<SirenMixerControls*>(this, 0x0Cu);
    }
    SirenMixerControls* PrimaryMixer() const {
        return Field<SirenMixerControls*>(this, 0x0Cu);
    }
    SirenMixerControls*& ActiveMixer() {
        return Field<SirenMixerControls*>(this, 0x10u);
    }
    SirenMixerControls* ActiveMixer() const {
        return Field<SirenMixerControls*>(this, 0x10u);
    }
    CarSfxContainer*& Owner() {
        return Field<CarSfxContainer*>(this, 0x14u);
    }
    CarSfxContainer* Owner() const {
        return Field<CarSfxContainer*>(this, 0x14u);
    }
    CarSfxContainer*& ActiveOwner() {
        return Field<CarSfxContainer*>(this, 0x18u);
    }
    CarSfxContainer* ActiveOwner() const {
        return Field<CarSfxContainer*>(this, 0x18u);
    }
    AudioVoice*& Voice() { return Field<AudioVoice*>(this, 0x28u); }
    AudioVoice* Voice() const { return Field<AudioVoice*>(this, 0x28u); }
    float& ModeChangeTimer() { return Field<float>(this, 0x2Cu); }
    int& CachedMode() { return Field<int>(this, 0x38u); }
    int CachedMode() const { return Field<int>(this, 0x38u); }
    int& PreviousMode() { return Field<int>(this, 0x3Cu); }
};

class CarSfxContainer {
public:
    static constexpr std::size_t MinimumReadableSize = 0x44u;

    CarSfxContext* Context() const {
        return Field<CarSfxContext*>(this, 0x0Cu);
    }
    int Channel() const { return Field<int>(this, 0x10u); }
    int OwnerType() const { return Field<int>(this, 0x14u); }
    CarSfxComponent*& PrimaryComponents() {
        return Field<CarSfxComponent*>(this, 0x20u);
    }
    CarSfxComponent* PrimaryComponents() const {
        return Field<CarSfxComponent*>(this, 0x20u);
    }
    CarSfxComponent*& ActiveComponents() {
        return Field<CarSfxComponent*>(this, 0x24u);
    }
    CarSfxComponent* ActiveComponents() const {
        return Field<CarSfxComponent*>(this, 0x24u);
    }
    int& ActiveComponentCount() { return Field<int>(this, 0x2Cu); }
    int ActiveComponentCount() const { return Field<int>(this, 0x2Cu); }
    int PrimaryComponentCount() const { return Field<int>(this, 0x30u); }
    VehicleAudioState*& State() {
        return Field<VehicleAudioState*>(this, 0x34u);
    }
    VehicleAudioState* State() const {
        return Field<VehicleAudioState*>(this, 0x34u);
    }
    std::uint8_t Active() const {
        return Field<std::uint8_t>(this, 0x38u);
    }
    float AudioFrameSeconds() const {
        return Field<float>(this, 0x40u);
    }
};

}  // namespace game
