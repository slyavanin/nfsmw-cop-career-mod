#pragma once

#include <cstddef>
#include <cstdint>

#include "platform/mw05/interface_slots.hpp"

namespace game::slot
{
inline constexpr std::size_t SimableOwnerHandle = 13;
inline constexpr std::size_t CopManagerVehicleSpawningEnabled = 1;
inline constexpr std::size_t FEObjectClone = 1;

inline constexpr std::size_t FrontendScreenVirtualCount = 5u;
inline constexpr std::size_t FrontendControllerVirtualCount = 17u;
inline constexpr std::size_t IconOptionVirtualCount = 2;
inline constexpr std::size_t AttachableVirtualCount = 4;

inline constexpr std::size_t EaxCopReportArrest = 56;
inline constexpr std::size_t MusicFlowStartInteractive = 15;
inline constexpr std::size_t MusicFlowLastValidatedSlot = 16;

inline constexpr std::size_t SimableKill = 2;
inline constexpr std::size_t SimableGetAttributes = 17;
inline constexpr std::size_t VehicleGetSimable = 1;
inline constexpr std::size_t VehiclePosition = 3;
inline constexpr std::size_t VehicleName = 19;
inline constexpr std::size_t VehicleDestroyed = 31;
inline constexpr std::size_t VehicleActive = 34;
inline constexpr std::size_t VehiclePerformance = 53;
inline constexpr std::size_t VehicleDriverClass = 22;
inline constexpr std::size_t VehicleLoading = 23;
inline constexpr std::size_t VehicleSetOnGround = 26;
inline constexpr std::size_t VehicleActivate = 32;
inline constexpr std::size_t VehicleDeactivate = 33;
inline constexpr std::size_t VehicleSetSpeed = 37;
inline constexpr std::size_t VehicleVisible = 29;
inline constexpr std::size_t RacerStart = 2;
inline constexpr std::size_t FlowReset = 5;
inline constexpr std::size_t FlowSetState = 3;
inline constexpr std::size_t FlowVirtualCount = 6;

inline constexpr std::size_t RigidBodySetLinearVelocity = 24;
inline constexpr std::size_t RigidBodySetAngularVelocity = 25;
inline constexpr std::size_t HudHeatMeterSetHeat = 1;
inline constexpr std::size_t HudHeatMeterSetOverride = 2;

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
inline constexpr std::size_t PursuitDestructor = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::Destructor);
inline constexpr std::size_t PursuitIsTarget = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::IsTarget);
inline constexpr std::size_t PursuitTarget = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::GetTarget);
inline constexpr std::size_t PursuitCopCount = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::GetNumCops);
inline constexpr std::size_t PursuitHelicopterSpawnCount = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumHeliSpawns);
inline constexpr std::size_t PursuitFullyEngagedCopCount = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumCopsFullyEngaged);
// Stock dispatcher publishes slot 6 to pursuit-board slot 7, whose FNG text
// has the 00:00.00 elapsed-pursuit template. It is not the BACKUP countdown.
inline constexpr std::size_t PursuitElapsedSeconds = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetPursuitDuration);
inline constexpr std::size_t PursuitEvadeLevel = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::GetEvadeLevel);
inline constexpr std::size_t PursuitCooldownSecondsRemaining = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetCoolDownTimeRemaining);
inline constexpr std::size_t PursuitCooldownSecondsRequired = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetCoolDownTimeRequired);
// Value consumed by HudPursuitBoard's UNITS display. It is distinct from
// GetCopCount: stock code derives it from dispatch totals and removals.
inline constexpr std::size_t PursuitPerpInSight = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::IsPerpInSight);
inline constexpr std::size_t PursuitBailed = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::IsPursuitBailed);
inline constexpr std::size_t PursuitCollapseActive = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::IsCollapseActive);
inline constexpr std::size_t PursuitAttemptingToReacquire = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::AttemptingToReAcquire);
inline constexpr std::size_t PursuitLastKnownLocation = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetLastKnownLocation);
inline constexpr std::size_t PursuitRoadBlock = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::GetRoadBlock);
inline constexpr std::size_t PursuitNearestRoadBlockCop = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNearestCopInRoadblock);
inline constexpr std::size_t PursuitRequestGroundSupport = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::RequestGroundSupport);
inline constexpr std::size_t PursuitClearGroundSupportRequest = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::ClearGroundSupportRequest);
inline constexpr std::size_t PursuitIsSupportVehicle = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::IsSupportVehicle);
inline constexpr std::size_t PursuitCopRequest = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::CopRequest);
inline constexpr std::size_t PursuitRoadBlockRequestPending = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::PendingRoadBlockRequest);
inline constexpr std::size_t PursuitFinisherActive = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::IsFinisherActive);
inline constexpr std::size_t PursuitFinisherAttemptSeconds = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::TimeToFinisherAttempt);
inline constexpr std::size_t PursuitArrestProgress = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::TimeUntilBusted);
inline constexpr std::size_t PursuitCanShowBusted = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::PursuitMeterCanShowBusted);
inline constexpr std::size_t PursuitFormationType = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetFormationType);
inline constexpr std::size_t PursuitEndFormation = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::EndCurrentFormation);
inline constexpr std::size_t PursuitShouldTerminate = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::ShouldEnd);
inline constexpr std::size_t PursuitIsPerpBusted = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::IsPerpBusted);
inline constexpr std::size_t PursuitAddVehicle = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::AddVehicle);
inline constexpr std::size_t PursuitRemoveVehicle = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::RemoveVehicle);
inline constexpr std::size_t PursuitAddRoadBlock = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::AddRoadBlock);
inline constexpr std::size_t PursuitRequestRoadBlock = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::RequestRoadBlock);
inline constexpr std::size_t PursuitSupportRequest = PursuitRequestRoadBlock;
inline constexpr std::size_t PursuitHelicopterActive = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::IsHeliInPursuit);
inline constexpr std::size_t PursuitIsPlayerPursuit = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::IsPlayerPursuit);
inline constexpr std::size_t PursuitContingentHasActiveCops = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::ContingentHasActiveCops);
inline constexpr std::size_t PursuitDamagedCopCount = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumCopsDamaged);
inline constexpr std::size_t PursuitDestroyedCopCount = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumCopsDestroyed);
inline constexpr std::size_t PursuitNotifyCopDestroyed = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::IncNumCopsDestroyed);
inline constexpr std::size_t PursuitTotalCopCount = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetTotalNumCopsInvolved);
inline constexpr std::size_t PursuitRoadblocksDodged = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumRoadblocksDodged);
inline constexpr std::size_t PursuitRoadblocksDeployed = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumRoadblocksDeployed);
inline constexpr std::size_t PursuitPropertyDamageValue = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetValueOfPropertyDamaged);
inline constexpr std::size_t PursuitPropertyDamageCount = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumPropertyDamaged);
inline constexpr std::size_t PursuitTrafficCarsHit = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumTrafficCarsHit);
inline constexpr std::size_t PursuitSpikeStripsDodged = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumSpikeStripsDodged);
inline constexpr std::size_t PursuitSpikeStripsDeployed = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumSpikeStripsDeployed);
inline constexpr std::size_t PursuitHelicopterSpikeStripsDeployed = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumHeliSpikeStripDeployed);
inline constexpr std::size_t PursuitCopCarsDeployed = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumCopCarsDeployed);
inline constexpr std::size_t PursuitSupportVehiclesDeployed = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumSupportVehiclesDeployed);
inline constexpr std::size_t PursuitCopsInWave = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumCopsInWave);
inline constexpr std::size_t PursuitCopsRemainingInWave = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetNumCopsRemainingInWave);
// Backward-compatible name used by the HUD bridge. Slot 52 is the native
// remaining-wave count; that is precisely the UNITS value dispatched by HUD.
inline constexpr std::size_t PursuitHudUnitCount = PursuitCopsRemainingInWave;
inline constexpr std::size_t PursuitCopDestroyedBonusMultiplier = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetCopDestroyedBonusMultiplier);
inline constexpr std::size_t PursuitRecentCopDestroyedRepPoints = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetMostRecentCopDestroyedRepPoints);
inline constexpr std::size_t PursuitRecentCopDestroyedType = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetMostRecentCopDestroyedType);
inline constexpr std::size_t PursuitCalculateStateCost = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::CalcTotalCostToState);
inline constexpr std::size_t PursuitAddVehicleToContingent = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::AddVehicleToContingent);
inline constexpr std::size_t PursuitNotifyRoadblockDodged = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::NotifyRoadblockDodged);
inline constexpr std::size_t PursuitNotifyRoadblockDeployed = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::NotifyRoadblockDeployed);
inline constexpr std::size_t PursuitNotifyCopDamaged = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::NotifyCopDamaged);
inline constexpr std::size_t PursuitNotifyPropertyDamaged = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::NotifyPropertyDamaged);
inline constexpr std::size_t PursuitNotifyTrafficCarHit = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::NotifyTrafficCarHit);
inline constexpr std::size_t PursuitNotifySpikeStripsDodged = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::NotifySpikeStripsDodged);
inline constexpr std::size_t PursuitNotifySpikeStripDeployed = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::NotifySpikeStripDeployed);
inline constexpr std::size_t PursuitNotifyHelicopterSpikeStrips = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::NotifyHeliSpikeStripDeployed);
inline constexpr std::size_t PursuitNotifyCopCarDeployed = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::NotifyCopCarDeployed);
inline constexpr std::size_t PursuitNotifySupportVehicleDeployed = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::NotifySupportVehicleDeployed);
inline constexpr std::size_t PursuitBail = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::BailPursuit);
// IPursuit::GetStatus (0x433B60) reads AIPursuit +0x218.
inline constexpr std::size_t PursuitStatus = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::GetPursuitStatus);
inline constexpr std::size_t PursuitBackupCountdown = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetTimeToBackupSpawned);
inline constexpr std::size_t PursuitSkidHitEnabled = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::SkidHitEnabled);
inline constexpr std::size_t PursuitBackupEta = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::GetBackupETA);
inline constexpr std::size_t PursuitIsJerk = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::GetIsAJerk);
inline constexpr std::size_t PursuitMinimumDistanceToTarget = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetMinDistanceToTarget);
inline constexpr std::size_t PursuitSpikesHit = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::SpikesHit);
inline constexpr std::size_t PursuitEndEnteringSafehouse = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::EndPursuitEnteringSafehouse);
inline constexpr std::size_t PursuitEnterSafehouseOnDone = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetEnterSafehouseOnDone);
inline constexpr std::size_t PursuitLockAttributes = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::LockInPursuitAttribs);
inline constexpr std::size_t PursuitSetBustedTimerToZero = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::SetBustedTimerToZero);
inline constexpr std::size_t PursuitLevelAttributes = static_cast<std::size_t>(
    cpa::nfs::mw05::IPursuitSlot::GetPursuitLevelAttrib);
inline constexpr std::size_t PursuitMethodCount = static_cast<std::size_t>(cpa::nfs::mw05::IPursuitSlot::Count);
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
inline constexpr std::size_t EaxCopAttemptVehicleStop = 0x80u / sizeof(void*);
inline constexpr std::size_t EaxCopSetupBullhorn = 0x12Cu / sizeof(void*);
inline constexpr std::size_t EaxCopReportSuspectUTurn = 0xCCu / sizeof(void*);
inline constexpr std::size_t EaxCopReportSuspectBehaviour = 0xC4u / sizeof(void*);
inline constexpr std::size_t EaxCopReportSuspectBrake = 0x194u / sizeof(void*);
inline constexpr std::size_t EaxCopReportFocusChange = 0x13Cu / sizeof(void*);
inline constexpr std::size_t EaxCopReportSpotted = 0x140u / sizeof(void*);
inline constexpr std::size_t EaxCopReportCollisionCivilian = 0x204u / sizeof(void*);
inline constexpr std::size_t EaxCopLostVisual = 0xD4u / sizeof(void*);
inline constexpr std::size_t EaxCopRegainVisual = 0xD8u / sizeof(void*);
inline constexpr std::size_t CopSpawnServiceEnqueue = 7u;
inline constexpr std::size_t CopSpawnServiceReset = 11u;
} // namespace game::slot
