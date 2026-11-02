#pragma once

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05::layout
{
inline constexpr std::size_t VehicleAiGoal = 0x78;
inline constexpr std::size_t IntrusiveListNext = 0;
inline constexpr std::size_t GenericMessageExtent = 0x44;
inline constexpr std::size_t GenericMessageFirstLine = 0x3C;
inline constexpr std::size_t HudPresentationExtent = 0x20;
inline constexpr std::size_t HudCameraMask = 0x18;
inline constexpr std::size_t HudContextMask = 0x1C;
inline constexpr std::size_t SoundAiPursuitDuration = 0x140;

inline constexpr std::size_t CarSelectNodePadding = 3;
inline constexpr unsigned IntrusiveListDirectionCount = 2u;

inline constexpr std::size_t ComObjectSize = 2 * sizeof(void*);
inline constexpr std::size_t IntrusiveListLinkSize = 2 * sizeof(void*);
inline constexpr std::size_t NativeVectorAlignment = 16;

inline constexpr std::size_t AttributeInstanceCollection = 4;
inline constexpr std::size_t AttributeInstanceCollectionExtent = 8;
inline constexpr std::size_t SimableHandle = 8;
inline constexpr std::size_t SimableHandleExtent = 12;
inline constexpr std::size_t ActiveVehicleListSize = 16;
inline constexpr std::size_t ActiveVehicleListCount = 12;
inline constexpr std::size_t ActiveVehicleListData = 4;
inline constexpr std::size_t RacerRankParticipant = 4;

inline constexpr std::size_t VehicleAudioDiagnosticA0 = 0xA0u;
inline constexpr std::size_t VehicleAudioDiagnostic90 = 0x90;
inline constexpr std::size_t VehicleAudioDiagnostic94 = 0x94;
inline constexpr std::size_t VehicleAudioDiagnostic95 = 0x95;
inline constexpr std::size_t VehicleAudioDiagnostic96 = 0x96;
inline constexpr std::size_t VehicleAudioDiagnostic97 = 0x97;
inline constexpr std::size_t VehicleAudioDiagnostic6C = 0x6C;
inline constexpr std::size_t VehicleAudioDiagnostic78 = 0x78u;
inline constexpr std::size_t VehicleAudioDiagnostic7C = 0x7Cu;
inline constexpr std::size_t VehicleAudioDiagnostic80 = 0x80u;
inline constexpr std::size_t VehicleAudioDiagnostic84 = 0x84u;
inline constexpr std::size_t VehicleAudioDiagnostic88 = 0x88u;
inline constexpr std::size_t VehicleAudioDiagnostic8C = 0x8Cu;

inline constexpr std::size_t AttributeCollectionSize = 0x24;
inline constexpr std::size_t AttributeCollectionKey = 0x20;
inline constexpr std::size_t SetupFlowSize = 0x20;
inline constexpr std::size_t SetupFlowFlag18 = 0x18;
inline constexpr std::size_t SetupFlowFlag19 = 0x19;
inline constexpr std::size_t TextureInfoSize = 0x28u;
inline constexpr std::size_t TextureInfoNameHash = 0x24u;
inline constexpr std::size_t RaceParametersReadableSize = 0x14u;
inline constexpr std::size_t SimParamSize = 0x10;
inline constexpr std::size_t VehicleParamsSize = 0x30;
inline constexpr std::size_t WorldCollisionResultSize = 0x58;

inline constexpr std::size_t SimableKilled = 0x1C;
inline constexpr std::size_t SimableKilledExtent = 0x1D;
inline constexpr std::size_t HudPursuitBoardSize = 0xD8u;
inline constexpr std::size_t HudBustedMeterSize = 0x58u;
inline constexpr std::size_t HudBustedMeterVisible = 0x38u;
inline constexpr std::size_t HudBustedMeterProgress = 0x3Cu;
inline constexpr std::size_t HudBustedMeterReady = 0x40u;
inline constexpr std::size_t HudBustedMeterBusted = 0x50u;
inline constexpr std::size_t HudBustedMeterPreviousBusted = 0x51u;
inline constexpr std::size_t HudGetAwayMeterSize = 0x48u;
inline constexpr std::size_t HudGetAwayMeterVisible = 0x38u;
inline constexpr std::size_t HudHeatMeter = 0x2D8u;
inline constexpr std::size_t HudHeatMeterSize = 0x58u;

inline constexpr std::size_t RacerDriveTaskReadableSize = 0x4C;
inline constexpr std::size_t RacerDriveTaskVehicle = 0x3C;
inline constexpr std::size_t RacerDriveTaskRigidBody = 0x48;
inline constexpr std::size_t MusicControlMessageSize = 0x1Cu;
inline constexpr std::size_t FrontendCharacterMapSize = 0x204u;
inline constexpr std::size_t CarSelectSelectedNode = 0x34u;
inline constexpr std::size_t CarSelectSelectedNodeExtent = 0x38u;
inline constexpr std::size_t CarSelectList = 0x2Cu;
inline constexpr std::size_t CarSelectSize = 0x1B0u;
inline constexpr std::size_t CarSelectSelectionIndex = 0x1A8u;
inline constexpr std::size_t CarSelectNodeSize = 16u;
inline constexpr std::size_t CarSelectNodeKey = 8u;
inline constexpr std::size_t CarSelectNodeLocked = 12u;
inline constexpr std::size_t FrontendDatabaseModeExtent = 0x130u;
inline constexpr std::size_t AudioManagerSettings = 0x24;
inline constexpr std::size_t AudioManagerSettingsExtent = 0x28;
inline constexpr std::size_t AudioSettingsCarVolume = 0x18;
inline constexpr std::size_t AudioSettingsCarVolumeExtent = 0x1C;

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
inline constexpr std::size_t PursuitPoliceVehicles = 0x18u;
inline constexpr int PursuitPoliceCapacity = 20;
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
// IPursuit secondary interface field read by GetRoadBlock (0x433980).
// AIPursuit::AddRoadBlock (0x40AE30) writes this single current-block slot.
inline constexpr std::size_t PursuitCurrentRoadBlock = 0x84u;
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
inline constexpr std::size_t CopManagerCopInterface = 0x54u;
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
inline constexpr std::size_t SoundAiRoadblockFlow = 0x208u;
inline constexpr std::size_t SetupFlowStage = 0x0Cu;
inline constexpr std::size_t SetupFlowState = 0x04u;
inline constexpr std::size_t SetupFlowType = 0x10u;
inline constexpr std::size_t SetupFlowReportingUnit = 0x1Au;
inline constexpr std::size_t StrategyFlowStage = 0x0Cu;
inline constexpr std::size_t RoadblockFlowFlags = 0x24u;
// 71B0F2..71B0FB: the request/reply pair has been submitted for this block.
inline constexpr std::uint32_t RoadblockFlowRequestReported = 0x400u;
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
inline constexpr std::size_t HudWidgetPointerExtent = HudGetAwayMeter + sizeof(void*);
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
// IconScroller::Notify checks this byte before accepting BUTTON_PRESSED.
inline constexpr std::size_t IconScrollerAcceptEnabled = 0x57u;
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
inline constexpr std::size_t IconOptionInputBlocked = 0x20u;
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
inline constexpr std::size_t RacerPublishedRanking = RacerRanking + sizeof(int);
} // namespace NFSMWSDK::MW05::layout
