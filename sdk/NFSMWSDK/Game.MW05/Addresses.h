#pragma once

#include <NFSMWSDK/Core/Memory.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05
{
// Preferred-image addresses for the supported speed.exe build. Callers must
// pass these through GameMemory::Rebase() before dereferencing them.
namespace address
{
inline constexpr std::uintptr_t PreferredImageBase = NFSMWSDK::PreferredImageBase;

namespace function
{
inline constexpr std::uintptr_t FEngAnimateObject = 0x00524920u;
inline constexpr std::uintptr_t FEngSetNamedTexture = 0x00527EE0u;
inline constexpr std::uintptr_t PursuitFormationType = 0x0040AA70u;
inline constexpr std::uintptr_t PursuitCollapseActive = 0x00433930u;
inline constexpr std::uintptr_t StartPolicePatrol = 0x00423320u;
inline constexpr std::uintptr_t IsCustomizationPartLocked = 0x007A4E50u;
inline constexpr std::uintptr_t GetCustomizationUnlockHash = 0x007B5EF0u;
inline constexpr std::uintptr_t GetPhysicsUpgradeMaxLevel = 0x00672E80u;
inline constexpr std::uintptr_t SelectGlobalPursuitLevelAttrib = 0x00419910u;
inline constexpr std::uintptr_t PursuitCopRequest = 0x0042BA50u;
inline constexpr std::uintptr_t PlacePursuitCop = 0x00430E60u;
inline constexpr std::uintptr_t SetupFlowReset = 0x00700780u;
inline constexpr std::uintptr_t FlowSetState = 0x00700680u;
inline constexpr std::uintptr_t CreateYesNoDialog = 0x00598BB0u;
inline constexpr std::uintptr_t MinimapPoliceVisibilityGate = 0x00579E48u;
inline constexpr std::uintptr_t QueryRaceVehicleCache = 0x5E8A20;
inline constexpr std::uintptr_t GetRacerInterfaceHandle = 0x403850;

inline constexpr std::uintptr_t HudHeatMeterSetHeat = 0x005668B0u;
inline constexpr std::uintptr_t HudHeatMeterSetOverride = 0x005668D0u;

inline constexpr std::uintptr_t UpdateMinimapPoliceVehicle = 0x00579E00u;
inline constexpr std::uintptr_t EncodeFrontendText = 0x0057E8A0u;
inline constexpr std::uintptr_t AllocateCarSelectNode = 0x00652AD0u;
inline constexpr std::uintptr_t FreeCarSelectNode = 0x00652B00u;
inline constexpr std::uintptr_t SelectCarSelectIndex = 0x007B4E20u;
inline constexpr std::uintptr_t QueueSmsMessage = 0x005F5120u;
inline constexpr std::uintptr_t BuildDealerCarList = 0x007BF7B0u;
inline constexpr std::uintptr_t GetDealerCarPrice = 0x00581730u;
inline constexpr std::uintptr_t GetSmsMessage = 0x0056D720u;
inline constexpr std::uintptr_t GetLocalizedString = 0x0056BB80u;
inline constexpr std::uintptr_t MailboxMessageLimitPatch = 0x00548B30u;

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
inline constexpr std::uintptr_t StartAiCopPursuit = 0x0042AB80u;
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
// Career winner payout calls this float-returning RaceParameters method.
inline constexpr std::uintptr_t GetRaceCashReward = 0x005FB920u;
inline constexpr std::uintptr_t GetRaceMaximumHeatLevel = 0x005FC2C0u;
// IRacerBustState. ReworkExtras uses this interface to query whether an AI
// racer is ready to be arrested and to commit the arrest.
inline constexpr std::uintptr_t GetRacerBustStateInterfaceHandle = 0x00405000u;
inline constexpr std::uintptr_t ConstructAiTarget = 0x00418000u;
inline constexpr std::uintptr_t DestroyAiTarget = 0x00418070u;
inline constexpr std::uintptr_t GetPlayerGameElement = 0x00612370u;
inline constexpr std::uintptr_t GetRacerGameElement = 0x0060DB60u;
inline constexpr std::uintptr_t GetRaceType = 0x005FAA20u;
// Standard race-completion entry used by checkpoint/lap scripts for both
// player and AI participants. Police races intercept this entry and publish
// their arrest outcome through GRaceStatusView instead of replaying a lap finish.
inline constexpr std::uintptr_t NotifyRaceFinished = 0x006119F0u;
// Queues EShowRaceOverMessage for the first local player. This is only the
// transient placement message; it does not open the post-race frontend.
inline constexpr std::uintptr_t ShowRaceOverMessage = 0x006120C0u;
// Game.ShowWinningPostRaceScreen: cdecl void(), native PhotoFinish entry.
inline constexpr std::uintptr_t ShowWinningPostRaceScreen = 0x0060E240u;
// Gameplay handle resolution: thiscall GActivity*(const uint32_t* key).
inline constexpr std::uintptr_t ResolveGameplayActivity = 0x005E29E0u;
// Game.NotifyRacePlacement: cdecl void(GActivity*, ISimable*, int placement).
inline constexpr std::uintptr_t NotifyRacePlacement = 0x0060AA00u;
// Game.NotifyActivityFinsihed (native spelling): cdecl void(GActivity*).
inline constexpr std::uintptr_t NotifyActivityFinished = 0x00605420u;
// The game's frame-event arena allocator. Native event producers allocate
// their variable-sized E* messages here before invoking the event
// constructor.
inline constexpr std::uintptr_t AllocateEvent = 0x00627400u;
// EShowResults constructor. Result type zero selects PostRace_Results.fng;
// type one selects PostRace_Pursuit.fng.
inline constexpr std::uintptr_t ConstructShowResultsEvent = 0x00642140u;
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
inline constexpr std::uintptr_t FEngLoadPackage = FEngPushNoControlPackage;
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
inline constexpr std::uintptr_t IconScrollerGetCurrentOptionIndex = 0x0050E780u;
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
inline constexpr std::uintptr_t FEPackageConnectObjectResources = 0x005B87E0u;
inline constexpr std::uintptr_t FEPackageBuildMouseObjectStateList = 0x005B88F0u;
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
// Stock source-record initialization: FEPlayerCarDB constructor 0x590FE3..0x591010.
inline constexpr std::uintptr_t InitializeFECarRecord = 0x005815B0u;
inline constexpr std::uintptr_t ConstructPVehicleAttributes = 0x004E4EA0u;
inline constexpr std::uintptr_t AttributeGet = 0x00454810u;
inline constexpr std::uintptr_t DestroyAttributeInstance = 0x0045A430u;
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
inline constexpr std::uintptr_t SoundAiUpdatePoliceVehicles = 0x00720DC0u;
// Native MPerpBusted handler for an AI-controlled offender. Unlike the local
// player handler, it asks an active EAXCop to report the arrest over radio.
inline constexpr std::uintptr_t SoundAiMessageAiPerpBusted = 0x0070AD10u;
// EAXCop::Setup_AttmptVehStp is the initial RADIO report (SetupFlow
// 0x719D9F). It must not be repeated by the bullhorn controller.
inline constexpr std::uintptr_t EaxCopAttemptVehicleStop = 0x00717DC0u;
// EAXCop::Setup_Bullhorn. Stock SoundAI calls this through virtual slot
// +0x12C when an active police unit requests the suspect to stop. It queues
// the dedicated Setup_Bullhorn speech event and does not advance the
// dispatcher conversation flow.
inline constexpr std::uintptr_t EaxCopSetupBullhorn = 0x00718DF0u;
// Stock EAXCop responses to observations produced by the pursued vehicle.
// PlayerCar's sound-only police actor is not driven by AICopCar's observation
// task, so the police-player bridge invokes these exact virtuals after its
// own target-kinematics classifier recognizes the corresponding maneuver.
inline constexpr std::uintptr_t EaxCopReportSuspectUTurn = 0x00718FF0u;
inline constexpr std::uintptr_t EaxCopReportSuspectBehaviour = 0x00718EE0u;
inline constexpr std::uintptr_t EaxCopReportSuspectBrake = 0x00719420u;
// These neighboring methods are retained explicitly to prevent the previous
// slot/address aliases from being reintroduced.
inline constexpr std::uintptr_t EaxCopReportFocusChange = 0x00719060u;
inline constexpr std::uintptr_t EaxCopReportSpotted = 0x007199D0u;
inline constexpr std::uintptr_t EaxCopReportCollisionCivilian = 0x00719360u;
// EAXCop::LostVisual, virtual slot 53. This emits the stock "lost target"
// report and must be suppressed only during atomic arrest/retarget hand-offs.
inline constexpr std::uintptr_t EaxCopLostVisual = 0x00718BE0u;
// Positive counterpart used by stock AI cops when the pursued vehicle becomes
// visible again. PlayerCar publishes it through its registered EAXCop actor.
inline constexpr std::uintptr_t EaxCopRegainVisual = 0x00718C50u;
// Activates the selected EAXCop and assigns it as the primary pursuit unit.
// The stock StrategyFlow requires this before asking an inactive unit to
// submit its initial pursuit report.
inline constexpr std::uintptr_t SoundAiMakeLeader = 0x00713310u;
// SetupFlow::Update dispatches its own state (0x71E413 -> 0x719CC0).
// SoundAI owns SetupFlow at +0x1FC, distinct from StrategyFlow at +0x200.
inline constexpr std::uintptr_t SoundAiSetupFlowUpdate = 0x0071E3F0u;
// Native speech queue cleanup used when SoundAI resumes a pursuit (0x720A9E).
inline constexpr std::uintptr_t ClearPoliceSpeechQueue = 0x0070E570u;
// SetupFlow state 2 asks the dispatcher to acknowledge the reporting unit.
inline constexpr std::uintptr_t EaxDispatchAcknowledgePursuit = 0x00717500u;
inline constexpr std::uintptr_t SoundAiRoadblockFlowUpdate = 0x007200B0u;
inline constexpr std::uintptr_t EaxDispatchRoadblockReply = 0x00717740u;
// Native MusicFlow mode transitions. TryStartPursuitMusic is the gameplay
// controller's complete transition: it validates the current audio state,
// clears the previous EA Trax/race event, then invokes MusicFlow's
// StartInteractive virtual. Calling StartInteractive directly leaves the old
// event latched and can put MusicFlow into a silent mode 1.
inline constexpr std::uintptr_t MusicFlowTryStartPursuitMusic = 0x004E7500u;
// StopInteractive releases only mode 1 and lets the gameplay music controller
// choose the next appropriate mode.
inline constexpr std::uintptr_t MusicFlowStopInteractive = 0x004DF0B0u;
inline constexpr std::uintptr_t MusicFlowStartLicensed = 0x004DF110u;
inline constexpr std::uintptr_t MusicFlowStartInteractive = 0x004DF1C0u;
// MusicFlow's native "Control" message receiver. The stock SoundAI pursuit
// activity publishes a normalized 0..127 value through this receiver every
// frame. Police-player mode supplies the same signal with the AI racer as
// the perpetrator and PlayerCar as the pursuing unit.
inline constexpr std::uintptr_t MusicFlowSetControl = 0x004DFB80u;
// GRaceStatus::SetActivelyRacing. Completing a police objective does not
// pass PlayerCar through the normal finish-line trigger, so the objective
// controller invokes this stock setter after publishing every racer result.
inline constexpr std::uintptr_t RaceStatusSetActivelyRacing = 0x00604050u;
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
inline constexpr std::uintptr_t GetPursuitSupportRequest = RequestPursuitRoadBlock;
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
inline constexpr std::uintptr_t SetPursuitBoardSecondaryVisible = 0x00568C90u;
inline constexpr std::uintptr_t SetPursuitBoardAuxiliaryProgress = 0x00568CA0u;
inline constexpr std::uintptr_t SetPursuitBoardArrestProgress = 0x00595A40u;
inline constexpr std::uintptr_t SetPursuitBoardBackupSeconds = 0x00568CC0u;
inline constexpr std::uintptr_t SetPursuitBoardTargetInSight = 0x00568CE0u;
inline constexpr std::uintptr_t SetPursuitBoardElapsedSeconds = 0x00568CF0u;
inline constexpr std::uintptr_t SetPursuitBoardGaugeCurrent = 0x00568D30u;
inline constexpr std::uintptr_t SetPursuitBoardGaugeMaximum = 0x00568D50u;
inline constexpr std::uintptr_t SetPursuitBoardUnitCount = 0x00568D60u;
inline constexpr std::uintptr_t SetPursuitBoardTakedownCount = 0x00595AF0u;
inline constexpr std::uintptr_t SetPursuitBoardInfractionCount = 0x00568E30u;
inline constexpr std::uintptr_t SetPursuitBoardScore = 0x00568E80u;
inline constexpr std::uintptr_t SetPursuitBoardSpecialUnitPresent = 0x00568E90u;
inline constexpr std::uintptr_t SetPursuitBoardBounty = 0x00568EA0u;
} // namespace function

namespace callsite
{
// Helicopter visibility: optional IPerpetrator level-profile lookup.
inline constexpr std::uintptr_t HelicopterTargetLevelProfile = 0x00417135u;
inline constexpr std::uintptr_t HelicopterPursuitLevelProfile = 0x00412F73u;
inline constexpr std::uintptr_t PursuitContingentPolicy = 0x00424110u;
inline constexpr std::uintptr_t CorrectCameraCollision[] = {0x00477480u, 0x0047DDCBu, 0x00483935u, 0x0048398Fu};
inline constexpr std::uintptr_t CameraWorldCollision[] = {0x00470E93u, 0x00472103u};
inline constexpr std::uintptr_t OffRoadTargetInterfaces = 0x00420503u;
inline constexpr std::uintptr_t OffRoadTargetContinuation = 0x00420508u;
inline constexpr std::uintptr_t OffRoadDirectionReturn = 0x00420EA6u;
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
// Same constructor -> AddOption call for the conditional Rap Sheet item.
// Police Career suppresses it before native carousel finalization.
inline constexpr std::uintptr_t CareerRapSheetAddOption = 0x00532364u;
// SoundAI::UpdateStateMachines -> SoundAI::SyncPursuit.
inline constexpr std::uintptr_t SoundAiSyncPursuit = 0x00720887u;
// After local-offender telemetry and native actor updates, before speech queues.
inline constexpr std::uintptr_t SoundAiUpdateVoiceActors = 0x00721625u;
// Internal AICopManager::Update call to AIPursuit::AddVehicle. This is a
// hook site inside UpdateCopManager, not a standalone function entry.
inline constexpr std::uintptr_t CopManagerAddVehicle = 0x0043EE8Fu;
} // namespace callsite

namespace global
{
inline constexpr std::uintptr_t CareerManager = 0x0091E00Cu;
inline constexpr std::uintptr_t CarTypeDatabase = 0x009B26A8u;
inline constexpr std::uintptr_t ActiveVehicleList = 0x92CD18;

inline constexpr std::uintptr_t MinimapShowAllPolice = 0x0091CF00u;
inline constexpr std::uintptr_t ActiveLanguage = 0x008F41C0u;
inline constexpr std::uintptr_t ActiveCharacterMap = 0x0091CF84u;
inline constexpr std::uintptr_t SmsContext = 0x0091E00Cu;
inline constexpr std::uintptr_t LanguageStringCount = 0x0091CF78u;

inline constexpr std::uintptr_t RaceStatus = 0x0091E000u;
inline constexpr std::uintptr_t CopManager = 0x0090D5F4u;
inline constexpr std::uintptr_t ActiveVehicleAudioComponents = 0x00913E74u;
inline constexpr std::uintptr_t ActiveVehicleAudioComponentCount = 0x00913E7Cu;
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
} // namespace global

namespace vtable
{
inline constexpr std::uintptr_t RaceVehicleCacheQuerySlot = 0x8A3A68;

inline constexpr std::uintptr_t HudHeatMeter = 0x008A1F50u;
inline constexpr std::uintptr_t HudHeatMeterInterface = 0x008A1F44u;
inline constexpr std::uintptr_t HudWidgetArray = 0x008A2538u;
inline constexpr std::uintptr_t HudMinimap = 0x008A2040u;
inline constexpr std::uintptr_t HudPursuitBoard = 0x008A2468u;
inline constexpr std::uintptr_t HudPursuitBoardInterface = 0x008A2428u;
inline constexpr std::uintptr_t PlayerVehicle = 0x008AC06Cu;
inline constexpr std::uintptr_t CopVehicle = 0x008AC0B4u;
inline constexpr std::uintptr_t AiVehicle = 0x008AC0FCu;
inline constexpr std::uintptr_t CARSFX_Siren = 0x00899954u;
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
inline constexpr std::uintptr_t RoadblockFlow = 0x008B1F28u;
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
} // namespace vtable
} // namespace address
} // namespace NFSMWSDK::MW05
