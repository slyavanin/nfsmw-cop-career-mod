#pragma once

#include <cstddef>
#include <cstdint>

namespace game {

// Preferred-image addresses for the supported speed.exe build. Callers must
// pass these through GameMemory::Rebase() before dereferencing them.
namespace address {
inline constexpr std::uintptr_t PreferredImageBase = 0x00400000u;

namespace function {
inline constexpr std::uintptr_t CorrectCameraCollision = 0x00470FE0u;
inline constexpr std::uintptr_t QueryWorldCollision = 0x007854B0u;
inline constexpr std::uintptr_t CameraColliderAccess = 0x004710B9u;
inline constexpr std::uintptr_t SimableKill = 0x006851D0u;
inline constexpr std::uintptr_t SimableGetRigidBody = 0x00686AB0u;
inline constexpr std::uintptr_t RigidBodyGetSimable = 0x00670DF0u;
// thiscall(WCollider*), no stack arguments. Releases the cached candidate lists.
inline constexpr std::uintptr_t ClearWorldColliderCache = 0x00782A30u;
// Instruction sites used to verify recovered collision layouts and semantics.
inline constexpr std::uintptr_t InitializeRigidBodyExclusionMask = 0x006B5BC6u;
inline constexpr std::uintptr_t InitializeWorldColliderExclusionMask = 0x00787510u;
inline constexpr std::uintptr_t FilterWorldCollisionInstance = 0x00783C98u;
// MSVC runtime _purecall reached by base-interface vtables during teardown.
inline constexpr std::uintptr_t PureCall = 0x007C5200u;
inline constexpr std::uintptr_t RacerDriveTaskUpdate = 0x00428720u;
inline constexpr std::uintptr_t VehicleForceStopOff = 0x006694C0u;
inline constexpr std::uintptr_t RaceStatusUpdateRanks = 0x005FDE80u;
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
// player and AI participants. Police races intercept this entry and publish
// their arrest outcome through CRaceStatus instead of replaying a lap finish.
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
inline constexpr std::uintptr_t KnockoutRacer = 0x00611440u;
inline constexpr std::uintptr_t GenericMessageRequest = 0x00568030u;
// Case-sensitive FEng/bString hash: starts at 0xFFFFFFFF and applies
// hash = hash * 33 + unsigned_char for every byte.
inline constexpr std::uintptr_t FEngHashString = 0x00460BF0u;
// Persistent FEng text primitives. Unlike GenericMessageRequest these update
// a text node directly and do not start an animation or assign an expiry.
inline constexpr std::uintptr_t FEngSetFormattedText = 0x005253B0u;
inline constexpr std::uintptr_t FEngSetNamedFormattedText = 0x005252D0u;
inline constexpr std::uintptr_t FEngShowObject = 0x00514CC0u;
inline constexpr std::uintptr_t FEngHideObject = 0x00514C70u;
inline constexpr std::uintptr_t FEngSetObjectCenter = 0x00525050u;
// cFEng wrapper around the native no-control package push. The historical
// FEngLoadPackage name is retained below because the HUD hook already exposes
// it under that name.
inline constexpr std::uintptr_t FEngPushNoControlPackage = 0x00516990u;
inline constexpr std::uintptr_t FEngLoadPackage =
    FEngPushNoControlPackage;
// Global ResourceFile entrypoints. CreateResourceFile inserts a descriptor
// into the global list; StartResourceFile schedules asynchronous reading and
// eventual decompression/bChunk dispatch.
inline constexpr std::uintptr_t CreateResourceFile = 0x0065FD30u;
inline constexpr std::uintptr_t StartResourceFile = 0x006616F0u;
inline constexpr std::uintptr_t FEngUnloadPackage = 0x005169B0u;
inline constexpr std::uintptr_t FEngFindPackage = 0x00516AF0u;
inline constexpr std::uintptr_t FEngIsPackageLoaded = 0x00516B50u;
inline constexpr std::uintptr_t FEngFindObject = 0x00524850u;
inline constexpr std::uintptr_t FEngFindImageObject = 0x005251A0u;
inline constexpr std::uintptr_t FEngFindTextObject = 0x005251E0u;
inline constexpr std::uintptr_t FEngSetLanguageHash = 0x00525220u;
inline constexpr std::uintptr_t FEngGetObjectCenter = 0x00524EE0u;
inline constexpr std::uintptr_t FEngGetObjectTopLeft = 0x00514FD0u;
inline constexpr std::uintptr_t FEngSetObjectTopLeft = 0x00524CC0u;
inline constexpr std::uintptr_t FEngGetObjectSize = 0x00515520u;
inline constexpr std::uintptr_t FEngSetObjectSize = 0x005155E0u;
inline constexpr std::uintptr_t FEngSetObjectTexture = 0x00515B90u;
// Global TPK lookup used by the renderer. Arguments are texture BINKEY,
// returnDefault and includeUnloadedTextures respectively.
inline constexpr std::uintptr_t GetTextureInfo = 0x00503400u;
inline constexpr std::uintptr_t FEngSetButtonTexture = 0x00515BB0u;
inline constexpr std::uintptr_t FEngSetObjectRotationZ = 0x00514E20u;
// Message and screen-stack control. All three are cFEng __thiscall wrappers;
// their this pointer is the value stored in global::FEngManager.
inline constexpr std::uintptr_t FEngQueuePackageMessage = 0x00516C90u;
inline constexpr std::uintptr_t FEngPushScreen = 0x005257F0u;
inline constexpr std::uintptr_t FEngSwitchScreen = 0x00525940u;
inline constexpr std::uintptr_t FEngPopScreens = 0x005258B0u;
// Formats direct text and queues the stock context-selected dialog screen.
// One button, seven fixed arguments; 0x00598BB0 is the two-button wrapper.
inline constexpr std::uintptr_t CreateDirectGenericDialog = 0x00598970u;
// Frontend screen registry and stock icon-scroller building blocks.
inline constexpr std::uintptr_t RegisterFEngScreenFactory = 0x00571F30u;
inline constexpr std::uintptr_t GetFEngPackageLastButton = 0x00571E80u;
inline constexpr std::uintptr_t SetFEngPackageLastButton = 0x00571EB0u;
inline constexpr std::uintptr_t ConstructFrontendScreen = 0x00586290u;
inline constexpr std::uintptr_t ConstructIconOption = 0x00586FA0u;
inline constexpr std::uintptr_t ConstructIconScrollerMenu = 0x0059BC40u;
inline constexpr std::uintptr_t IconOptionBindObject = 0x00573270u;
inline constexpr std::uintptr_t IconScrollerAddOption = 0x00573960u;
inline constexpr std::uintptr_t IconScrollerGetCurrentOptionIndex =
    0x0050E780u;
inline constexpr std::uintptr_t IconScrollerSetInitialOption = 0x0050E7F0u;
inline constexpr std::uintptr_t IconScrollerNotify = 0x00587D30u;
inline constexpr std::uintptr_t IconScrollerRefresh = 0x00573870u;
// Native frontend heap and the deleting destructor used by the stock Career
// IconOption subclass. The latter preserves the game's ownership contract
// after a Police Career option is appended to the scroller.
inline constexpr std::uintptr_t GameAllocate = 0x00652AD0u;
inline constexpr std::uintptr_t DestroyMainMenuIconOption = 0x00528AA0u;
// Main-menu factory/class methods. Factory registration is preferable to a
// raw entry hook when replacing the complete screen class.
inline constexpr std::uintptr_t CreateUIMain = 0x00570600u;
inline constexpr std::uintptr_t ConstructUIMain = 0x0054FC90u;
inline constexpr std::uintptr_t UIMainBuildOptions = 0x00544E50u;
inline constexpr std::uintptr_t UIMainNotify = 0x00559FC0u;
// React method used by the stock Career icon option. It selects either
// frontend mode 0x001 or 0x100 according to the active main-menu variant.
inline constexpr std::uintptr_t UIMainCareerOptionReact = 0x0051AC80u;
// React methods of the stock MainMenu_Sub Career options. Their visible
// labels are misleading: the third handler opens Car_Select.fng, while the
// second enters the racer-only new-career pipeline.
inline constexpr std::uintptr_t CareerContinueOptionReact = 0x0051FF10u;
inline constexpr std::uintptr_t CareerNewOptionReact = 0x00532150u;
inline constexpr std::uintptr_t CareerCarSelectOptionReact = 0x00532080u;
// FEPackage object lookup and the two post-clone rebuild passes used by the
// stock package loader. Police Career clones option_8 into option_9 before
// UIMain asks its IconScroller controller to bind the ninth visual slot.
inline constexpr std::uintptr_t FEPackageFindObjectByHash = 0x005B8550u;
inline constexpr std::uintptr_t FEPackageConnectObjectResources =
    0x005B87E0u;
inline constexpr std::uintptr_t FEPackageBuildMouseObjectStateList =
    0x005B88F0u;
// FEPackage::Startup is the common main-thread package activation boundary.
// The police fleet hook filters it to Car_Select.fng or GarageMain.fng before
// touching career data, then resumes this exact stock method through a
// trampoline.
inline constexpr std::uintptr_t FEPackageStartup = 0x005BC4D0u;
// Associates a parsed FNG PkHd chunk with one of the fixed native
// {package-name, screen-factory} records. Custom screens extend this exact
// boundary with stable records owned by the ASI.
inline constexpr std::uintptr_t AssociateFEngScreenFactory = 0x00585400u;
// Attaches a parsed FNG package to its frontend owner and dispatches the
// package-name hash through the fixed screen-factory table at 0x00571D60.
inline constexpr std::uintptr_t InstantiateFEngScreen = 0x00585520u;
// CCarSelect's selected-car presentation pass. It refreshes the two lower
// career values and the impound/heat groups whenever the carousel changes.
inline constexpr std::uintptr_t CarSelectRefresh = 0x007ADA50u;
// Car_Select.fng's concrete career-car controller Notify method. Its
// PAD_BUTTON0 branch at 0x007C2041 opens the stock Sell Car confirmation.
// This is deliberately the derived handler rather than the smaller common
// controller at 0x007AE680: the latter never receives keyboard `1` on the
// active Career Car Select screen.
inline constexpr std::uintptr_t CarSelectNotify = 0x007C1770u;
inline constexpr std::uintptr_t FEHashUpper = 0x005AF1C0u;
inline constexpr std::uintptr_t FindFEPresetCar = 0x00748130u;
inline constexpr std::uintptr_t CreateNewPresetCar = 0x00590A20u;
inline constexpr std::uintptr_t CreateNewCareerCar = 0x00599D20u;
// cFrontendDatabase's native car-stable baseline. GarageMain compares this
// copy when leaving and routes changes through the ordinary career save path.
inline constexpr std::uintptr_t CaptureCarStable = 0x0057FC50u;
inline constexpr std::uintptr_t ScriptSpawnCop = 0x0060A670u;
// ScriptSpawnCop's final target: queues a concrete police vehicle at an
// explicit world transform after the service reset call.
inline constexpr std::uintptr_t CopSpawnServiceEnqueue = 0x00439DD0u;
inline constexpr std::uintptr_t CopSpawnServiceReset = 0x00411410u;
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
inline constexpr std::uintptr_t SoundAiUpdateVoiceActors = 0x0071CC80u;
inline constexpr std::uintptr_t AttribFindCollection = 0x00456050u;
inline constexpr std::uintptr_t AttribAssignCollection = 0x0045A760u;
inline constexpr std::uintptr_t EaxCopReportArrest = 0x00718B70u;
// SoundAI::UpdatePoliceVehicles scans the native AI-cop roster and publishes
// the nearest police-unit distance consumed by the pursuit music producer.
// PlayerCar is not part of that roster, so the plugin contributes it after
// the native scan has completed.
inline constexpr std::uintptr_t SoundAiUpdatePoliceVehicles =
    0x00720DC0u;
// Native MPerpBusted handler for an AI-controlled offender. Unlike the local
// player handler, it asks an active EAXCop to report the arrest over radio.
inline constexpr std::uintptr_t SoundAiMessageAiPerpBusted =
    0x0070AD10u;
// EAXCop::Setup_AttmptVehStp is the initial RADIO report (SetupFlow
// 0x719D9F). It must not be repeated by the bullhorn controller.
inline constexpr std::uintptr_t EaxCopAttemptVehicleStop =
    0x00717DC0u;
// EAXCop::Setup_Bullhorn. Stock SoundAI calls this through virtual slot
// +0x12C when an active police unit requests the suspect to stop. It queues
// the dedicated Setup_Bullhorn speech event and does not advance the
// dispatcher conversation flow.
inline constexpr std::uintptr_t EaxCopSetupBullhorn =
    0x00718DF0u;
// Stock EAXCop responses to observations produced by the pursued vehicle.
// PlayerCar's sound-only police actor is not driven by AICopCar's observation
// task, so the police-player bridge invokes these exact virtuals after its
// own target-kinematics classifier recognizes the corresponding maneuver.
inline constexpr std::uintptr_t EaxCopReportSuspectUTurn =
    0x00718FF0u;
inline constexpr std::uintptr_t EaxCopReportSuspectBehaviour =
    0x00718EE0u;
inline constexpr std::uintptr_t EaxCopReportSuspectBrake =
    0x00719420u;
// These neighboring methods are retained explicitly to prevent the previous
// slot/address aliases from being reintroduced.
inline constexpr std::uintptr_t EaxCopReportFocusChange =
    0x00719060u;
inline constexpr std::uintptr_t EaxCopReportSpotted =
    0x007199D0u;
inline constexpr std::uintptr_t EaxCopReportCollisionCivilian =
    0x00719360u;
// EAXCop::LostVisual, virtual slot 53. This emits the stock "lost target"
// report and must be suppressed only during atomic arrest/retarget hand-offs.
inline constexpr std::uintptr_t EaxCopLostVisual = 0x00718BE0u;
// Positive counterpart used by stock AI cops when the pursued vehicle becomes
// visible again. PlayerCar publishes it through its registered EAXCop actor.
inline constexpr std::uintptr_t EaxCopRegainVisual = 0x00718C50u;
// Activates the selected EAXCop and assigns it as the primary pursuit unit.
// The stock StrategyFlow requires this before asking an inactive unit to
// submit its initial pursuit report.
inline constexpr std::uintptr_t SoundAiMakeLeader =
    0x00713310u;
// SetupFlow::Update dispatches its own state (0x71E413 -> 0x719CC0).
// SoundAI owns SetupFlow at +0x1FC, distinct from StrategyFlow at +0x200.
inline constexpr std::uintptr_t SoundAiSetupFlowUpdate = 0x0071E3F0u;
inline constexpr std::uintptr_t SoundAiRoadblockFlowUpdate =
    0x00720090u;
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
// IPursuit::RequestRoadBlock. The police-player bridge also intercepts this
// request integer while seeding its first reinforcement; keep the legacy
// alias until that hook is renamed independently.
inline constexpr std::uintptr_t RequestPursuitRoadBlock = 0x004194B0u;
inline constexpr std::uintptr_t GetPursuitSupportRequest =
    RequestPursuitRoadBlock;
// AIPursuit lifecycle and its native per-frame task. Construct returns the
// primary object; the activity factory returns its Sim::IActivity interface
// at primary +0x2C, while gameplay APIs consume IPursuit at primary +0x48.
inline constexpr std::uintptr_t ConstructAiPursuit = 0x00442D00u;
inline constexpr std::uintptr_t CreateAiPursuitActivity = 0x00443270u;
inline constexpr std::uintptr_t UpdateAiPursuit = 0x00443BA0u;
inline constexpr std::uintptr_t DestroyAiPursuit = 0x00433760u;
// IPursuit::CanShowBusted. In the original player-as-racer flow its result is
// consumed by local-player HUD/control code.
inline constexpr std::uintptr_t CanShowPursuitBusted = 0x00433BE0u;
// HudPursuitBoard model setters used by the stock HUD dispatcher.
inline constexpr std::uintptr_t SetPursuitBoardVisible = 0x00568C80u;
inline constexpr std::uintptr_t SetPursuitBoardSecondaryVisible =
    0x00568C90u;
inline constexpr std::uintptr_t SetPursuitBoardAuxiliaryProgress =
    0x00568CA0u;
inline constexpr std::uintptr_t SetPursuitBoardArrestProgress =
    0x00595A40u;
inline constexpr std::uintptr_t SetPursuitBoardBackupSeconds =
    0x00568CC0u;
inline constexpr std::uintptr_t SetPursuitBoardTargetInSight =
    0x00568CE0u;
inline constexpr std::uintptr_t SetPursuitBoardElapsedSeconds =
    0x00568CF0u;
inline constexpr std::uintptr_t SetPursuitBoardGaugeCurrent =
    0x00568D30u;
inline constexpr std::uintptr_t SetPursuitBoardGaugeMaximum =
    0x00568D50u;
inline constexpr std::uintptr_t SetPursuitBoardUnitCount = 0x00568D60u;
inline constexpr std::uintptr_t SetPursuitBoardTakedownCount =
    0x00595AF0u;
inline constexpr std::uintptr_t SetPursuitBoardInfractionCount =
    0x00568E30u;
inline constexpr std::uintptr_t SetPursuitBoardScore = 0x00568E80u;
inline constexpr std::uintptr_t SetPursuitBoardSpecialUnitPresent =
    0x00568E90u;
inline constexpr std::uintptr_t SetPursuitBoardBounty = 0x00568EA0u;
}  // namespace function

namespace callsite {
inline constexpr std::uintptr_t CorrectCameraCollision[] = {
    0x00477480u, 0x0047DDCBu, 0x00483935u, 0x0048398Fu};
inline constexpr std::uintptr_t CameraWorldCollision[] = {
    0x00470E93u, 0x00472103u};
inline constexpr std::uintptr_t OffRoadPerpetratorProfile = 0x00420726u;
inline constexpr std::uintptr_t OffRoadProfileLookup = 0x0042072Eu;
inline constexpr std::uintptr_t OffRoadProfileDefault = 0x00420740u;
// 579E00h draws police markers; 57A110h draws racer markers.
inline constexpr std::uintptr_t MinimapRacerIsActive = 0x0057A164u;
inline constexpr std::uintptr_t MinimapUpdatePolice = 0x0059DCFDu;
// Slot 7 of the driving task vtable observed on the arrested imprezawrx.
inline constexpr std::uintptr_t RacerDriveTaskUpdateSlot = 0x008910ACu;
// Tail jump from native racer bust bookkeeping, after flags/timers are updated.
inline constexpr std::uintptr_t RacerBustedUpdateRanks = 0x00600419u;
inline constexpr std::uintptr_t BuildVehicleAudioSnapshot = 0x004B166Fu;
// HudWidgetArray constructor -> FEngLoadPackage. The selected package name is
// HUD_SingleRace.fng for ordinary Sprint/Circuit gameplay.
inline constexpr std::uintptr_t HudPackageLoad = 0x005A6754u;
// Direct constructor call to UIMain::BuildOptions and its final
// GetFEngPackageLastButton call. Police Career chains both calls so its
// IconOption exists before the stock controller's +0x40 finalization pass.
inline constexpr std::uintptr_t UIMainBuildOptions = 0x0054FD11u;
inline constexpr std::uintptr_t UIMainFinalizeOptions = 0x005451F3u;
// Career screen constructor -> IconScrollerMenu::AddOption for the stock
// "New Career" item. Police variants suppress this call before the native
// controller finalizes positions and animation.
inline constexpr std::uintptr_t CareerNewAddOption = 0x005322C6u;
// SoundAI::UpdateStateMachines -> SoundAI::SyncPursuit.
inline constexpr std::uintptr_t SoundAiSyncPursuit = 0x00720887u;
// After local-offender telemetry and native actor updates, before speech queues.
inline constexpr std::uintptr_t SoundAiUpdateVoiceActors = 0x00721625u;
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
// Per-transition frontend context. The active package name is observed at
// +0x0C, with two constructor payload words at +0x10/+0x14.
inline constexpr std::uintptr_t FrontendTransitionContext = 0x0091CAE0u;
// cFrontendDatabase*. Player zero's UserProfile is stored at object +0x10.
inline constexpr std::uintptr_t FrontendDatabase = 0x0091CF90u;
// Fixed records used to remember the selected button for each FEng package.
inline constexpr std::uintptr_t FEngPackageInputStateBegin = 0x0091CFC0u;
inline constexpr std::uintptr_t FEngPackageInputStateEnd = 0x0091D218u;
// Imported kernel32 functions used by the native memory-card/save backend.
// Hooking these IAT slots lets Police Career bind its small identity sidecar
// to the exact profile file without replacing the game's serializer.
inline constexpr std::uintptr_t Kernel32CloseHandleIat = 0x00890078u;
inline constexpr std::uintptr_t Kernel32CreateFileAIat = 0x008902ACu;
// 178 {const char*, factory} records, end-exclusive.
inline constexpr std::uintptr_t FEngScreenFactoryTableBegin = 0x008F4320u;
inline constexpr std::uintptr_t FEngScreenFactoryTableEnd = 0x008F48B0u;
// Speech::SoundAI* used by EAXCop report methods.
inline constexpr std::uintptr_t SoundAi = 0x00993CC8u;
inline constexpr std::uintptr_t CopSpawnService = 0x0092C67Cu;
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
inline constexpr std::uintptr_t CopSpawnService = 0x00891900u;
// SoundAI +0x2C, returned by the activity factory and stored in
// AICopManager::mSpeech.
inline constexpr std::uintptr_t SoundAiActivity = 0x008B24C8u;
inline constexpr std::uintptr_t SoundAi = 0x008B24E4u;
inline constexpr std::uintptr_t EaxCop = 0x008B1FA0u;
inline constexpr std::uintptr_t EaxDispatch = 0x008B1E18u;
inline constexpr std::uintptr_t SetupFlow = 0x008B1EBCu;
inline constexpr std::uintptr_t StrategyFlow = 0x008B1EE0u;
inline constexpr std::uintptr_t RoadblockFlow = 0x008B259Cu;
inline constexpr std::uintptr_t MusicFlow = 0x00899B80u;
inline constexpr std::uintptr_t PursuitInterface = 0x00892770u;
inline constexpr std::uintptr_t PursuitListableInterface = 0x008928B4u;
inline constexpr std::uintptr_t PursuitActivityInterface = 0x008928D0u;
inline constexpr std::uintptr_t PursuitTaskInterface = 0x008928E4u;
inline constexpr std::uintptr_t PursuitPrimary = 0x008928ECu;
inline constexpr std::uintptr_t RacerBustStateInterface = 0x008AD324u;
inline constexpr std::uintptr_t LeaderBoard = 0x008A237Cu;
inline constexpr std::uintptr_t GenericMessage = 0x008A209Cu;
inline constexpr std::uintptr_t GenericMessageInterface = 0x008A2088u;
inline constexpr std::uintptr_t BustedMeter = 0x008A2484u;
inline constexpr std::uintptr_t BustedMeterInterface = 0x008A248Cu;
inline constexpr std::uintptr_t GetAwayMeter = 0x008A1EE8u;
inline constexpr std::uintptr_t GetAwayMeterInterface = 0x008A1EE0u;
inline constexpr std::uintptr_t FEObject = 0x008A2DF0u;
inline constexpr std::uintptr_t IconOption = 0x0089B8C8u;
inline constexpr std::uintptr_t IconScrollerMenu = 0x0089E4ACu;
inline constexpr std::uintptr_t UIMain = 0x0089EAD4u;
}  // namespace vtable
}  // namespace address

namespace feng_message {
inline constexpr std::uint32_t ButtonPressed = 0x0C407210u;
inline constexpr std::uint32_t PadAccept = 0x406415E3u;
inline constexpr std::uint32_t PadBack = 0x911AB364u;
inline constexpr std::uint32_t PadUp = 0x72619778u;
inline constexpr std::uint32_t PadLeft = 0x9120409Eu;
inline constexpr std::uint32_t PadRight = 0xB5971BF1u;
inline constexpr std::uint32_t PadButton0 = 0xC519BFBFu;
inline constexpr std::uint32_t PadButton4 = 0xC519BFC3u;
inline constexpr std::uint32_t PadButton5 = 0xC519BFC4u;
inline constexpr std::uint32_t ExitComplete = 0xE1FDE1D1u;
}  // namespace feng_message

namespace frontend_mode {
inline constexpr std::uint32_t MainMenuSubA = 0x001u;
inline constexpr std::uint32_t ChallengeSeries = 0x002u;
inline constexpr std::uint32_t MainMenuSubB = 0x004u;
inline constexpr std::uint32_t MemoryCard = 0x008u;
inline constexpr std::uint32_t MainMenuSubC = 0x010u;
inline constexpr std::uint32_t MyCars = 0x020u;
inline constexpr std::uint32_t LanServerSelect = 0x040u;
inline constexpr std::uint32_t ProfileManager = 0x080u;
inline constexpr std::uint32_t MainMenuSubOnline = 0x100u;
// GarageMain's camera-context selector at 0x007A1E70 reuses bit 8 to choose
// the stock angle_entry/final_career_manager pair.  The bit does not alter
// CCarSelect's Career list branch when bit 0 is also present.
inline constexpr std::uint32_t CareerManagerCamera = 0x100u;
inline constexpr std::uint32_t StockMask = 0x1FFu;
}  // namespace frontend_mode

namespace vehicle_light {
// VehicleFX::LightID mask used by stock AICopCar code. Native call paths at
// 0x00423448 and 0x00409842 pass the combined 0x7000 mask to IVehicle slots
// 40/41. Keeping the individual bits public also permits per-channel control.
inline constexpr std::uint32_t PoliceRed = 0x1000u;
inline constexpr std::uint32_t PoliceBlue = 0x2000u;
inline constexpr std::uint32_t PoliceCentre = 0x4000u;
inline constexpr std::uint32_t PoliceAll =
    PoliceRed | PoliceBlue | PoliceCentre;
}  // namespace vehicle_light

namespace vehicle_stop {
// IVehicle::ForceStopType flags. The native offender-busted path passes
// ForceStop. InputPlayer at 0x0068CFE0 consumes InstantStop; AI driving tasks
// need a separate physics override and cannot rely on these flags alone.
inline constexpr std::uint32_t ForceStop = 1u;
inline constexpr std::uint32_t InstantStop = 2u;
inline constexpr std::uint32_t ArrestedFreeRoam =
    ForceStop | InstantStop;
}  // namespace vehicle_stop

namespace slot {
inline constexpr std::size_t SimableGetRigidBody = 21u;
inline constexpr std::size_t RigidBodyGetSimable = 1u;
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
// Complete 81-entry IPursuit ABI. The next address after slot 80 belongs to
// another AIPursuit base-interface vtable and must never be indexed through
// IPursuit.
inline constexpr std::size_t PursuitDestructor = 0;
inline constexpr std::size_t PursuitIsTarget = 1;
inline constexpr std::size_t PursuitTarget = 2;
inline constexpr std::size_t PursuitCopCount = 3;
inline constexpr std::size_t PursuitHelicopterSpawnCount = 4;
inline constexpr std::size_t PursuitFullyEngagedCopCount = 5;
// Stock dispatcher publishes slot 6 to pursuit-board slot 7, whose FNG text
// has the 00:00.00 elapsed-pursuit template. It is not the BACKUP countdown.
inline constexpr std::size_t PursuitElapsedSeconds = 6;
inline constexpr std::size_t PursuitEvadeLevel = 7;
inline constexpr std::size_t PursuitCooldownSecondsRemaining = 8;
inline constexpr std::size_t PursuitCooldownSecondsRequired = 9;
// Value consumed by HudPursuitBoard's UNITS display. It is distinct from
// GetCopCount: stock code derives it from dispatch totals and removals.
inline constexpr std::size_t PursuitPerpInSight = 10;
inline constexpr std::size_t PursuitBailed = 11;
inline constexpr std::size_t PursuitCollapseActive = 12;
inline constexpr std::size_t PursuitAttemptingToReacquire = 13;
inline constexpr std::size_t PursuitLastKnownLocation = 14;
inline constexpr std::size_t PursuitRoadBlock = 15;
inline constexpr std::size_t PursuitNearestRoadBlockCop = 16;
inline constexpr std::size_t PursuitRequestGroundSupport = 17;
inline constexpr std::size_t PursuitClearGroundSupportRequest = 18;
inline constexpr std::size_t PursuitIsSupportVehicle = 19;
inline constexpr std::size_t PursuitCopRequest = 20;
inline constexpr std::size_t PursuitRoadBlockRequestPending = 21;
inline constexpr std::size_t PursuitFinisherActive = 22;
inline constexpr std::size_t PursuitFinisherAttemptSeconds = 23;
inline constexpr std::size_t PursuitArrestProgress = 24;
inline constexpr std::size_t PursuitCanShowBusted = 25;
inline constexpr std::size_t PursuitFormationType = 26;
inline constexpr std::size_t PursuitEndFormation = 27;
inline constexpr std::size_t PursuitShouldTerminate = 28;
inline constexpr std::size_t PursuitIsPerpBusted = 29;
inline constexpr std::size_t PursuitAddVehicle = 30;
inline constexpr std::size_t PursuitRemoveVehicle = 31;
inline constexpr std::size_t PursuitAddRoadBlock = 32;
inline constexpr std::size_t PursuitRequestRoadBlock = 33;
inline constexpr std::size_t PursuitSupportRequest =
    PursuitRequestRoadBlock;
inline constexpr std::size_t PursuitHelicopterActive = 34;
inline constexpr std::size_t PursuitIsPlayerPursuit = 35;
inline constexpr std::size_t PursuitContingentHasActiveCops = 36;
inline constexpr std::size_t PursuitDamagedCopCount = 37;
inline constexpr std::size_t PursuitDestroyedCopCount = 38;
inline constexpr std::size_t PursuitNotifyCopDestroyed = 39;
inline constexpr std::size_t PursuitTotalCopCount = 40;
inline constexpr std::size_t PursuitRoadblocksDodged = 41;
inline constexpr std::size_t PursuitRoadblocksDeployed = 42;
inline constexpr std::size_t PursuitPropertyDamageValue = 43;
inline constexpr std::size_t PursuitPropertyDamageCount = 44;
inline constexpr std::size_t PursuitTrafficCarsHit = 45;
inline constexpr std::size_t PursuitSpikeStripsDodged = 46;
inline constexpr std::size_t PursuitSpikeStripsDeployed = 47;
inline constexpr std::size_t PursuitHelicopterSpikeStripsDeployed = 48;
inline constexpr std::size_t PursuitCopCarsDeployed = 49;
inline constexpr std::size_t PursuitSupportVehiclesDeployed = 50;
inline constexpr std::size_t PursuitCopsInWave = 51;
inline constexpr std::size_t PursuitCopsRemainingInWave = 52;
// Backward-compatible name used by the HUD bridge. Slot 52 is the native
// remaining-wave count; that is precisely the UNITS value dispatched by HUD.
inline constexpr std::size_t PursuitHudUnitCount =
    PursuitCopsRemainingInWave;
inline constexpr std::size_t PursuitCopDestroyedBonusMultiplier = 53;
inline constexpr std::size_t PursuitRecentCopDestroyedRepPoints = 54;
inline constexpr std::size_t PursuitRecentCopDestroyedType = 55;
inline constexpr std::size_t PursuitCalculateStateCost = 56;
inline constexpr std::size_t PursuitAddVehicleToContingent = 57;
inline constexpr std::size_t PursuitNotifyRoadblockDodged = 58;
inline constexpr std::size_t PursuitNotifyRoadblockDeployed = 59;
inline constexpr std::size_t PursuitNotifyCopDamaged = 60;
inline constexpr std::size_t PursuitNotifyPropertyDamaged = 61;
inline constexpr std::size_t PursuitNotifyTrafficCarHit = 62;
inline constexpr std::size_t PursuitNotifySpikeStripsDodged = 63;
inline constexpr std::size_t PursuitNotifySpikeStripDeployed = 64;
inline constexpr std::size_t PursuitNotifyHelicopterSpikeStrips = 65;
inline constexpr std::size_t PursuitNotifyCopCarDeployed = 66;
inline constexpr std::size_t PursuitNotifySupportVehicleDeployed = 67;
inline constexpr std::size_t PursuitBail = 68;
// IPursuit::GetStatus (0x433B60) reads AIPursuit +0x218.
inline constexpr std::size_t PursuitStatus = 69;
inline constexpr std::size_t PursuitBackupCountdown = 70;
inline constexpr std::size_t PursuitSkidHitEnabled = 71;
inline constexpr std::size_t PursuitBackupEta = 72;
inline constexpr std::size_t PursuitIsJerk = 73;
inline constexpr std::size_t PursuitMinimumDistanceToTarget = 74;
inline constexpr std::size_t PursuitSpikesHit = 75;
inline constexpr std::size_t PursuitEndEnteringSafehouse = 76;
inline constexpr std::size_t PursuitEnterSafehouseOnDone = 77;
inline constexpr std::size_t PursuitLockAttributes = 78;
inline constexpr std::size_t PursuitSetBustedTimerToZero = 79;
inline constexpr std::size_t PursuitLevelAttributes = 80;
inline constexpr std::size_t PursuitMethodCount = 81;
// AIPursuit's offender-busted branch resolves IVehicle and calls
// ForceStopOn(ForceStop) at speed.exe:0x005E927B..0x005E9281. This is
// separate from the AIGoalStopShort command issued to police participants.
inline constexpr std::size_t VehicleForceStopOn = 27;
inline constexpr std::size_t RacerBustStateReset = 4;
inline constexpr std::size_t RacerBustStateReady = 6;
inline constexpr std::size_t RacerBustStateCommit = 7;
inline constexpr std::size_t PursuitBoardVisible = 1;
inline constexpr std::size_t PursuitBoardSecondaryVisible = 2;
inline constexpr std::size_t PursuitBoardAuxiliaryProgress = 3;
inline constexpr std::size_t PursuitBoardArrestProgress = 4;
inline constexpr std::size_t PursuitBoardBackupSeconds = 5;
inline constexpr std::size_t PursuitBoardTargetInSight = 6;
inline constexpr std::size_t PursuitBoardElapsedSeconds = 7;
inline constexpr std::size_t PursuitBoardGaugeCurrent = 8;
inline constexpr std::size_t PursuitBoardGaugeMaximum = 9;
inline constexpr std::size_t PursuitBoardUnitCount = 10;
inline constexpr std::size_t PursuitBoardTakedownCount = 11;
inline constexpr std::size_t PursuitBoardInfractionCount = 12;
inline constexpr std::size_t PursuitBoardScore = 13;
inline constexpr std::size_t PursuitBoardSpecialUnitPresent = 14;
inline constexpr std::size_t PursuitBoardBounty = 15;
inline constexpr std::size_t BustedMeterVisible = 1;
inline constexpr std::size_t BustedMeterReady = 2;
inline constexpr std::size_t BustedMeterProgress = 3;
inline constexpr std::size_t BustedMeterBusted = 4;
inline constexpr std::size_t GetAwayMeterVisible = 1;
inline constexpr std::size_t RoadblockFlowUpdate = 10;
inline constexpr std::size_t CarSfxSirenMethodCount = 13u;
inline constexpr std::size_t CarSfxBind = 5;
inline constexpr std::size_t CarSfxInitialize = 7;
inline constexpr std::size_t CarSfxUpdateSound = 10;
inline constexpr std::size_t LegacyGetTarget = 0x64u / sizeof(void*);
inline constexpr std::size_t AiVehicle = 2;
inline constexpr std::size_t ActivityAttach = 2;
inline constexpr std::size_t ActivityDetach = 3;
inline constexpr std::size_t EaxCopMethodCount = 130u;
inline constexpr std::size_t SoundAiMethodCount = 22u;
inline constexpr std::size_t EaxCopAttemptVehicleStop =
    0x80u / sizeof(void*);
inline constexpr std::size_t EaxCopSetupBullhorn =
    0x12Cu / sizeof(void*);
inline constexpr std::size_t EaxCopReportSuspectUTurn =
    0xCCu / sizeof(void*);
inline constexpr std::size_t EaxCopReportSuspectBehaviour =
    0xC4u / sizeof(void*);
inline constexpr std::size_t EaxCopReportSuspectBrake =
    0x194u / sizeof(void*);
inline constexpr std::size_t EaxCopReportFocusChange =
    0x13Cu / sizeof(void*);
inline constexpr std::size_t EaxCopReportSpotted =
    0x140u / sizeof(void*);
inline constexpr std::size_t EaxCopReportCollisionCivilian =
    0x204u / sizeof(void*);
inline constexpr std::size_t EaxCopLostVisual =
    0xD4u / sizeof(void*);
inline constexpr std::size_t EaxCopRegainVisual =
    0xD8u / sizeof(void*);
inline constexpr std::size_t CopSpawnServiceEnqueue = 7u;
inline constexpr std::size_t CopSpawnServiceReset = 11u;
}  // namespace slot

namespace layout {
inline constexpr std::size_t CameraWorldCollider = 0x24u;
// Offsets are relative to the named primary object, except the IRigidBody
// interface offset. Validated against local speed.exe SHA256 325304a2...a968.
inline constexpr std::size_t SimableRigidBody = 0x4Cu;
inline constexpr std::size_t RigidBodyInterface = 0x48u;
inline constexpr std::size_t RigidBodySimable = 0x34u;
inline constexpr std::size_t RigidBodyWorldCollider = 0xECu;
inline constexpr std::size_t RigidBodyExclusionMask = 0x104u;
inline constexpr std::size_t WorldColliderExclusionMask = 0x94u;
inline constexpr std::size_t WorldColliderSize = 0x98u;
inline constexpr std::size_t FEPackageName = 0x0Cu;
inline constexpr std::size_t FrontendDatabaseUserProfile = 0x10u;
// speed.exe 0x57F617-0x57F636 updates both UserProfile::CurrentCar and the
// active frontend-player slot whenever the stock career flow selects a car.
// Several frontend consumers (including 0x57C000) read the latter outside a
// career race, so changing only UserProfile::CurrentCar leaves the rendered
// and spawned car stale.
inline constexpr std::size_t FrontendDatabaseActivePlayer = 0x18u;
inline constexpr std::size_t FrontendDatabasePlayerState = 0x1Cu;
inline constexpr std::size_t FrontendDatabasePlayerStateStride = 0x18u;
inline constexpr std::size_t FrontendDatabasePlayerStateCurrentCar = 0x10u;
inline constexpr std::size_t FrontendDatabasePlayerCount = 2u;
inline constexpr std::size_t FrontendDatabaseMinimumReadableSize = 0x128u;
// The current career-car key.  GarageMain and the stock car-selection flow
// write the first DWORD of the selected FEPlayerCar record here.
inline constexpr std::size_t UserProfileCurrentCar = 0xA8u;
inline constexpr std::size_t UserProfileCurrentBin = 0xB0u;
inline constexpr std::size_t UserProfilePlayerCarDatabase = 0x414u;
inline constexpr std::size_t FEPlayerCarRecordOffset = 0x0000u;
inline constexpr std::size_t FEPlayerCarRecordStride = 0x14u;
inline constexpr std::size_t FEPlayerCarRecordCount = 200u;
// Preset records use their preset hash as Key.  Career copies replace Key
// with a unique database ID, but retain IdentityA/IdentityB from the source
// preset (speed.exe 0x590BD0), so those two fields identify the vehicle.
inline constexpr std::size_t FECarRecordKey = 0x00u;
inline constexpr std::size_t FECarRecordIdentityA = 0x04u;
inline constexpr std::size_t FECarRecordIdentityB = 0x08u;
inline constexpr std::size_t FECarRecordFilterBits = 0x0Cu;
inline constexpr std::size_t FEPresetCarIdentityA = 0x48u;
inline constexpr std::size_t FEPresetCarIdentityB = 0x50u;
inline constexpr std::size_t FECustomizationRecordOffset = 0x0FA0u;
inline constexpr std::size_t FECustomizationRecordStride = 0x198u;
inline constexpr std::size_t FECustomizationRecordCount = 75u;
inline constexpr std::size_t FECustomizationRecordAllocation = 0x194u;
inline constexpr std::size_t FECareerRecordOffset = 0x8728u;
inline constexpr std::size_t FECareerRecordStride = 0x38u;
inline constexpr std::size_t FECareerRecordCount = 25u;
// cFrontendDatabase::CaptureCarStable copies this complete native block.
inline constexpr std::size_t FEPlayerCarDatabaseSize = 0x8CC8u;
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
inline constexpr std::size_t PursuitTargetPosition = 0x10u;
// Number of police units accepted by native AIPursuit bookkeeping.
inline constexpr std::size_t PursuitNativePoliceCount = 0x20u;
// The live AIPursuit constructor installs IPursuit at object +0x48. These
// fields are therefore expressed relative to the secondary IPursuit
// interface, matching the native virtual accessors in speed.exe.
inline constexpr std::size_t PursuitObjectSize = 0x28Cu;
inline constexpr std::size_t PursuitInterfaceOffset = 0x48u;
inline constexpr std::size_t PursuitTargetObject = 0x74u;
inline constexpr std::size_t PursuitCurrentLevel = 0x98u;
inline constexpr std::size_t PursuitBaseHeat = 0x9Cu;
inline constexpr std::size_t PursuitMaximumHeat = 0xA0u;
inline constexpr std::size_t PursuitHeatScale = 0xA4u;
inline constexpr std::size_t PursuitAllowStats = 0xA8u;
inline constexpr std::size_t PursuitInFormationTimer = 0xACu;
inline constexpr std::size_t PursuitBreakerTimer = 0xB0u;
inline constexpr std::size_t PursuitElapsedSeconds = 0xB4u;
inline constexpr std::size_t PursuitCollapseActive = 0xB8u;
inline constexpr std::size_t PursuitFormationAttemptCount = 0xBCu;
inline constexpr std::size_t PursuitActiveFormation = 0xC0u;
inline constexpr std::size_t PursuitActiveFormationTime = 0xC4u;
inline constexpr std::size_t PursuitRoadBlockTimer = 0xC8u;
inline constexpr std::size_t PursuitSpawnCopTimer = 0xCCu;
inline constexpr std::size_t PursuitSpawnHelicopterTimer = 0xD0u;
inline constexpr std::size_t PursuitTestForHelicopterSearch = 0xD4u;
inline constexpr std::size_t PursuitForceHelicopterSpawn = 0xD5u;
inline constexpr std::size_t PursuitBustedTimer = 0xDCu;
inline constexpr std::size_t PursuitBustedIncrement = 0xE0u;
inline constexpr std::size_t PursuitBustedHudTime = 0xE4u;
inline constexpr std::size_t PursuitIsPerpBusted = 0xE8u;
inline constexpr std::size_t PursuitIsBailed = 0xE9u;
inline constexpr std::size_t PursuitCopDestroyedBonusTimer = 0xECu;
inline constexpr std::size_t PursuitCopDestroyedBonusMultiplier = 0xF0u;
inline constexpr std::size_t PursuitRecentCopDestroyedRepPoints = 0xF4u;
inline constexpr std::size_t PursuitRecentCopDestroyedType = 0xF8u;
inline constexpr std::size_t PursuitEvadeLevel = 0xFCu;
inline constexpr std::size_t PursuitCooldownSecondsRemaining = 0x100u;
inline constexpr std::size_t PursuitCooldownSecondsRequired = 0x104u;
inline constexpr std::size_t PursuitContingentEngagedPercent = 0x108u;
inline constexpr std::size_t PursuitFullyEngagedCopCount = 0x10Cu;
inline constexpr std::size_t PursuitMeter = 0x110u;
inline constexpr std::size_t PursuitPerpInSight = 0x114u;
inline constexpr std::size_t PursuitLastKnownLocation = 0x118u;
inline constexpr std::size_t PursuitHiddenZoneTime = 0x124u;
inline constexpr std::size_t PursuitTimeSinceAnyCopSawPerp = 0x128u;
inline constexpr std::size_t PursuitCooldownMeterDisplayed = 0x12Cu;
inline constexpr std::size_t PursuitMeterModeTimer = 0x130u;
inline constexpr std::size_t PursuitRepPointsPerMinute = 0x134u;
inline constexpr std::size_t PursuitTotalCopsInvolved = 0x138u;
inline constexpr std::size_t PursuitCopsDestroyed = 0x13Cu;
inline constexpr std::size_t PursuitRepPointsFromDisabledCops = 0x140u;
inline constexpr std::size_t PursuitCopsRequiredToEvade = 0x144u;
inline constexpr std::size_t PursuitCopsToTriggerBackup = 0x148u;
inline constexpr std::size_t PursuitFullyEngagedCopsEvaded = 0x14Cu;
inline constexpr std::size_t PursuitHelicopterSpawns = 0x150u;
inline constexpr std::size_t PursuitRoadblocksDodged = 0x154u;
inline constexpr std::size_t PursuitRoadblocksDeployed = 0x158u;
inline constexpr std::size_t PursuitCopsDamaged = 0x15Cu;
inline constexpr std::size_t PursuitCopsNeeded = 0x160u;
inline constexpr std::size_t PursuitCrossState = 0x164u;
inline constexpr std::size_t PursuitTrafficCarsHit = 0x168u;
inline constexpr std::size_t PursuitSpikeStripsDodged = 0x16Cu;
inline constexpr std::size_t PursuitFastSpawnNext = 0x170u;
inline constexpr std::size_t PursuitPropertyDamageValue = 0x174u;
inline constexpr std::size_t PursuitPropertyDamageCount = 0x178u;
inline constexpr std::size_t PursuitSpikeStripsDeployed = 0x17Cu;
inline constexpr std::size_t PursuitHelicopterSpikeStripsDeployed = 0x180u;
inline constexpr std::size_t PursuitCopCarsDeployed = 0x184u;
inline constexpr std::size_t PursuitSupportVehiclesDeployed = 0x188u;
inline constexpr std::size_t PursuitSupportVehiclesActive = 0x18Cu;
inline constexpr std::size_t PursuitNextRoadblockRequest = 0x190u;
inline constexpr std::size_t PursuitGroundSupportRequest = 0x194u;
inline constexpr std::size_t PursuitSupportCheckTimer = 0x210u;
inline constexpr std::size_t PursuitSupportPriorityCheckDone = 0x214u;
inline constexpr std::size_t PursuitState = 0x218u;
inline constexpr std::size_t PursuitStateTimer = 0x21Cu;
inline constexpr std::size_t PursuitMinimumDistanceToTarget = 0x220u;
inline constexpr std::size_t PursuitJerkLagPosition = 0x224u;
inline constexpr std::size_t PursuitJerkLagDistance = 0x230u;
inline constexpr std::size_t PursuitJerkLagSpeed = 0x234u;
inline constexpr std::size_t PursuitIsJerk = 0x238u;
inline constexpr std::size_t PursuitRoadblockCopsAdded = 0x23Cu;
inline constexpr std::size_t PursuitEnterSafehouseOnDone = 0x240u;
// AICopManager::Update compares the number of attached AI-owned police
// vehicles against this ceiling before it asks the native support profile to
// select and spawn another unit. PlayerCar is deliberately not included.
inline constexpr std::size_t CopManagerActivePoliceCount = 0x94u;
inline constexpr std::size_t CopManagerMaximumPoliceCount = 0x98u;
// AICopManager::mPursuitRequestVehicle. The stock visual-detection path
// writes an IVehicle here and OnTask consumes it to create/join a pursuit.
inline constexpr std::size_t CopManagerPursuitRequestVehicle = 0xC0u;
inline constexpr std::size_t CopManagerNoNewPursuitsOrCops = 0xB4u;
// Native support request selected by AICopManager::Update. The manager writes
// the request size first and its owning IPursuit second, then consumes both
// through the stock spawn path at 0x43DD30.
inline constexpr std::size_t CopManagerSupportRequestCount = 0xB8u;
inline constexpr std::size_t CopManagerSupportRequestPursuit = 0xBCu;
// Native AI-owned police IVehicle roster. Update() walks this vector before
// pursuit requests and performs concrete AI lifecycle/roadblock operations on
// every entry. PlayerCar must not be inserted: the +0xC0 request path can add
// it to AIPursuit directly through the sidecar IPursuitAI interface.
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
// ConstructSoundAI allocates 0x258 bytes before calling the constructor.
inline constexpr std::size_t SoundAiObjectSize = 0x258u;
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
// Updated by SoundAI::UpdatePerpetratorData. The native producer smooths this
// value as the target's absolute speed in miles per hour.
inline constexpr std::size_t SoundAiPerpSpeedMph = 0x108u;
inline constexpr std::size_t SoundAiPursuit = 0x130u;
inline constexpr std::size_t SoundAiAiPursuit = 0x134u;
inline constexpr std::size_t SoundAiFocus = 0x138u;
// Minimum world-space distance from the offender to a police vehicle. Stock
// code populates it only from vehicles recognized as native AI cops.
inline constexpr std::size_t SoundAiNearestCopDistance = 0x13Cu;
// Number of police observations accepted by the current native scan. The
// producer smooths it independently from the registered voice-actor count.
inline constexpr std::size_t SoundAiCopObservationCount = 0x148u;
inline constexpr std::size_t SoundAiPursuitState = 0x1D4u;
inline constexpr std::uint32_t SoundAiFlagBusted = 0x80u;
inline constexpr int SoundAiFocusPursuit = 1;
inline constexpr int SoundAiFocusStrategy = 2;
inline constexpr int SoundAiFocusAnytime = 5;
inline constexpr int SoundAiFocusLost = 666;
inline constexpr int SoundAiFocusTerminal = 999;
inline constexpr int SoundAiPursuitStateActive = 0;
inline constexpr int SoundAiPursuitStateInactive = 2;
inline constexpr std::size_t SoundAiSetupFlow = 0x1FCu;
inline constexpr std::size_t SoundAiStrategyFlow = 0x200u;
inline constexpr std::size_t SoundAiRoadblockFlow = 0x204u;
inline constexpr std::size_t SetupFlowStage = 0x0Cu;
inline constexpr std::size_t StrategyFlowStage = 0x0Cu;
inline constexpr std::size_t RoadblockFlowFlags = 0x24u;
inline constexpr std::size_t MusicFlowFlags = 0x114u;
// MusicFlow::Control stores the current and previous signed-byte intensity
// at +0x138/+0x139 before forwarding it to the active interactive stem.
inline constexpr std::size_t MusicFlowControl = 0x138u;
inline constexpr std::size_t MusicFlowPreviousControl = 0x139u;
inline constexpr std::size_t MusicFlowCurrentSlot = 0x13Cu;
inline constexpr std::size_t MusicFlowCurrentEvent = 0x128u;
inline constexpr std::size_t MusicFlowPreviousEvent = 0x12Cu;
inline constexpr std::size_t MusicFlowTrack = 0x144u;
inline constexpr std::size_t MusicFlowMode = 0x148u;
inline constexpr std::size_t MusicFlowSlotStride = 0x74u;
inline constexpr std::size_t MusicFlowSlotState = 0x60u;
// AudioManager owns a secondary gameplay-music context at +0x24. Its +0x28
// counter gates both TryStartPursuitMusic and the mode-1 MusicFlow update.
// The ordinary local-player pursuit owns this reference. PlayerCar-as-cop
// does not enter that stock ownership path in either a closed race or free
// roam, so the bridge leases one reference for the complete pursuit lifetime.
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
// Native actor getters 0x700290 / 0x7002B0 / 0x7002F0.
inline constexpr std::size_t EaxCopDistance = 0x2Cu;
inline constexpr std::size_t EaxCopActive = 0x35u;
inline constexpr std::size_t EaxCopHasSight = 0x36u;
inline constexpr std::size_t SoundAiPerpAttributes = 0x168u;
inline constexpr std::size_t SoundAiHeat = 0x104u;
// ConstructEAXCop allocates the complete concrete actor at this size.
inline constexpr std::size_t EaxCopObjectSize = 0x74u;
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
inline constexpr std::size_t FEObjectVTable = 0x00u;
inline constexpr std::size_t FEObjectNext = 0x04u;
inline constexpr std::size_t FEObjectPrevious = 0x08u;
inline constexpr std::size_t FEObjectGuid = 0x0Cu;
inline constexpr std::size_t FEObjectNameHash = 0x10u;
inline constexpr std::size_t FEObjectName = 0x14u;
inline constexpr std::size_t FEObjectType = 0x18u;
inline constexpr std::size_t FEObjectFlags = 0x1Cu;
inline constexpr std::size_t FEObjectResourceIndex = 0x20u;
inline constexpr std::size_t FEObjectHandle = 0x24u;
inline constexpr std::size_t FEObjectUserParam = 0x28u;
inline constexpr std::size_t FEObjectRenderState = 0x2Cu;
inline constexpr std::size_t FEObjectDataSize = 0x30u;
inline constexpr std::size_t FEObjectResponses = 0x34u;
inline constexpr std::size_t FEObjectScripts = 0x44u;
inline constexpr std::size_t FEObjectCurrentScript = 0x54u;
inline constexpr std::size_t FEObjectCached = 0x58u;
inline constexpr std::size_t FEObjectSize = 0x5Cu;
inline constexpr std::size_t FEPackageObjectList = 0x44u;
inline constexpr std::size_t FEPackageObjectCount = 0x48u;
inline constexpr std::size_t FEPackageObjectHead = 0x4Cu;
inline constexpr std::size_t FEPackageObjectTail = 0x50u;
inline constexpr std::size_t FEGroupChildCount = 0x60u;
inline constexpr std::size_t FEGroupFirstChild = 0x64u;
inline constexpr std::size_t FERenderStateCenterX = 0x1Cu;
inline constexpr std::size_t FERenderStateCenterY = 0x20u;
inline constexpr std::size_t FERenderStateScaleX = 0x38u;
inline constexpr std::size_t FERenderStateScaleY = 0x3Cu;
inline constexpr std::uint32_t FEObjectHidden = 0x00000001u;
inline constexpr int FEObjectTypeText = 2;
inline constexpr int FEObjectTypeGroup = 5;
// Base frontend screen and IconScrollerMenu layout. UIMain adds one byte at
// +0x148 and occupies 0x14C bytes in this executable.
inline constexpr std::size_t FrontendScreenActive = 0x04u;
inline constexpr std::size_t FrontendScreenMode = 0x0Cu;
inline constexpr std::size_t FrontendScreenPackageName = 0x10u;
inline constexpr std::size_t FrontendScreenConstructorPayload = 0x14u;
inline constexpr std::size_t IconScrollerController = 0x2Cu;
inline constexpr std::size_t IconScrollerCurrentOption = 0x38u;
// Controller +0x24 is the one-based number used to format the next option_N
// image name. Extra Options may consume option_9 before Police Career runs.
inline constexpr std::size_t IconScrollerNextOptionIndex = 0x50u;
// The carousel builder caches its right padding/boundary option during the
// controller finalization pass.
inline constexpr std::size_t IconScrollerRightBoundaryOption = 0x5Cu;
inline constexpr std::size_t IconScrollerPrimaryText = 0x12Cu;
inline constexpr std::size_t IconScrollerDeferredMessage = 0x138u;
inline constexpr std::size_t IconScrollerDeferredObject = 0x13Cu;
inline constexpr std::size_t IconScrollerDeferredParam1 = 0x140u;
inline constexpr std::size_t IconScrollerDeferredParam2 = 0x144u;
inline constexpr std::size_t UIMainToggleState = 0x148u;
inline constexpr std::size_t UIMainSize = 0x14Cu;
// IconOption is 0x4C bytes. Custom variants may allocate a larger derived
// object, but stock code owns and destroys it through the option vtable.
inline constexpr std::size_t IconOptionIconHash = 0x0Cu;
inline constexpr std::size_t IconOptionBoundObject = 0x10u;
inline constexpr std::size_t IconOptionNextLink = 0x04u;
inline constexpr std::size_t IconOptionPreviousLink = 0x08u;
inline constexpr std::size_t IconOptionCarouselPosition = 0x14u;
inline constexpr std::size_t IconOptionPackageName = 0x18u;
inline constexpr std::size_t IconOptionLabelHash = 0x2Cu;
inline constexpr std::size_t IconOptionAuxiliaryHash = 0x30u;
inline constexpr std::size_t IconOptionEnabled = 0x44u;
inline constexpr std::size_t IconOptionLocked = 0x45u;
inline constexpr std::size_t IconOptionSize = 0x4Cu;
inline constexpr std::size_t FrontendDatabaseScreenCount = 0x19Cu;
inline constexpr std::size_t FrontendDatabaseMainMenuMode = 0x12Cu;
inline constexpr std::size_t FEngPackageInputStateStride = 0x0Cu;
inline constexpr std::size_t FEngPackageInputStateHash = 0x00u;
inline constexpr std::size_t FEngPackageInputStateLastButton = 0x04u;
inline constexpr std::size_t FEngPackageInputStateModeSnapshot = 0x08u;
inline constexpr std::size_t HudPursuitBoardVisible = 0x38u;
// HudPursuitBoard model fields. The secondary interface begins at +0x30, so
// its slot setters write the primary offsets listed here. ArrestProgress is a
// signed arrest/evade value; the busted argument is the only stock path that
// forces the terminal value 1.0 and emits the busted notification.
inline constexpr std::size_t HudPursuitBoardSecondaryVisible = 0x39u;
inline constexpr std::size_t HudPursuitBoardAuxiliaryProgress = 0x3Cu;
inline constexpr std::size_t HudPursuitBoardArrestProgress = 0x40u;
inline constexpr std::size_t HudPursuitBoardBackupSeconds = 0x44u;
inline constexpr std::size_t HudPursuitBoardTargetInSight = 0x48u;
inline constexpr std::size_t HudPursuitBoardElapsedSeconds = 0x4Cu;
inline constexpr std::size_t HudPursuitBoardGaugeCurrent = 0x50u;
inline constexpr std::size_t HudPursuitBoardGaugeMaximum = 0x54u;
inline constexpr std::size_t HudPursuitBoardUnitCount = 0x58u;
inline constexpr std::size_t HudPursuitBoardTakedownCount = 0x5Cu;
inline constexpr std::size_t HudPursuitBoardInfractionCount = 0x60u;
inline constexpr std::size_t HudPursuitBoardScore = 0x64u;
inline constexpr std::size_t HudPursuitBoardSpecialUnitPresent = 0x68u;
inline constexpr std::size_t HudPursuitBoardBounty = 0x6Cu;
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
