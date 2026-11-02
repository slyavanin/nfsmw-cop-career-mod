#include <NFSMODSDK/Game.MW05/Abi/Pursuit.h>
#include "pursuit/pursuit.hpp"
#include "pursuit/cop_manager.hpp"
#include "core/vector3.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
IPursuitView::IPursuitView(NativeType* pNativePursuit) :
    m_pNativePursuit(pNativePursuit)
{
}

bool IPursuitView::IsValid() const
{
    return GameMemory::IsReadable(m_pNativePursuit) && *reinterpret_cast<void**>(m_pNativePursuit) == reinterpret_cast<
               void*>(GameMemory::Rebase(mw05::address::vtable::PursuitInterface));
}

IPursuitView::NativeType* IPursuitView::GetNativeObject() const
{
    return IsValid() ? m_pNativePursuit : nullptr;
}

CAITarget IPursuitView::GetTarget() const
{
    using Function = native::AITarget*(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetVirtualFunction<Function>(m_pNativePursuit, mw05::slot::PursuitTarget);
    return CAITarget(function ? function(m_pNativePursuit) : nullptr);
}

PursuitDiagnosticState IPursuitView::GetDiagnosticState() const
{
    PursuitDiagnosticState state{};
    if (!IsValid())
    {
        return state;
    }
    if (GameMemory::IsReadable(m_pNativePursuit, mw05::layout::PursuitCooldownSecondsRemaining + sizeof(float)))
    {
        state.participantsReadable = true;
        state.participantCount = mw05::GetField<int>(m_pNativePursuit, mw05::layout::PursuitNativePoliceCount);
        state.cooldownSecondsRemaining =
            mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitCooldownSecondsRemaining);
    }
    if (GameMemory::IsReadable(m_pNativePursuit, mw05::layout::PursuitPerpInSight + sizeof(std::uint8_t)))
    {
        state.perpInSight = mw05::GetField<std::uint8_t>(m_pNativePursuit, mw05::layout::PursuitPerpInSight) ? 1 : 0;
    }
    return state;
}

PursuitTakedownDetails IPursuitView::GetTakedownDetails() const
{
    if (!IsValid()
        || !GameMemory::IsReadable(
            m_pNativePursuit, mw05::layout::PursuitRecentCopDestroyedType + sizeof(std::uint32_t)))
    {
        return {};
    }
    return {
        mw05::GetField<std::uint32_t>(m_pNativePursuit, mw05::layout::PursuitRecentCopDestroyedType),
        mw05::GetField<int>(m_pNativePursuit, mw05::layout::PursuitCopDestroyedBonusMultiplier),
        mw05::GetField<int>(m_pNativePursuit, mw05::layout::PursuitRecentCopDestroyedRepPoints)};
}

NFSMODSDK::MW05::ISimable* IPursuitView::GetTargetSimable() const
{
    return GetTarget().GetSimable();
}

PursuitFormation IPursuitView::GetFormationType() const
{
    // StrategyFlow reads IPursuit +68h at 71A5BB, then passes the result
    // directly to EAXCop +A0h (RollingStrategy_InitStrategy) at 71A5FE.

    const auto method = GetMethodAddress(mw05::abi::IPursuitSlot::GetFormationType);
    if (!IsValid() || reinterpret_cast<std::uintptr_t>(method) != GameMemory::Rebase(
            mw05::address::function::PursuitFormationType
        ) || !GameMemory::MatchesCode(
            mw05::address::function::PursuitFormationType,
            mw05::abi::Pursuit::FormationTypeSignature
        ))
    {
        return PursuitFormation::None;
    }
    using Function = int(NFSMOD_THISCALL*)(native::IPursuit*);
    const int value = reinterpret_cast<Function>(method)(m_pNativePursuit);
    return value >= static_cast<int>(PursuitFormation::None) && value <= static_cast<int>(
               PursuitFormation::StaggerFollow)
               ? static_cast<PursuitFormation>(value)
               : PursuitFormation::None;
}

bool IPursuitView::IsCollapseActive() const
{
    const auto method = GetMethodAddress(mw05::abi::IPursuitSlot::IsCollapseActive);
    if (!IsValid() || reinterpret_cast<std::uintptr_t>(method) != GameMemory::Rebase(
            mw05::address::function::PursuitCollapseActive
        ) || !GameMemory::MatchesCode(
            mw05::address::function::PursuitCollapseActive,
            mw05::abi::Pursuit::CollapseActiveSignature
        ))
    {
        return false;
    }
    return reinterpret_cast<bool(NFSMOD_THISCALL*)(native::IPursuit*)>(method)(m_pNativePursuit);
}

int IPursuitView::GetNumCops() const
{
    using Function = int(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        mw05::slot::PursuitCopCount
    );
    return function ? function(m_pNativePursuit) : 0;
}

native::IVehicle* IPursuitView::GetCopVehicle(int index) const
{
    if (!IsValid() || !GameMemory::IsReadable(m_pNativePursuit, mw05::layout::PursuitNativePoliceCount + sizeof(int)))
    {
        return nullptr;
    }
    const int count = mw05::GetField<const int>(m_pNativePursuit, mw05::layout::PursuitNativePoliceCount);
    if (count < 0 || count > mw05::layout::PursuitPoliceCapacity || index < 0 || index >= count)
    {
        return nullptr;
    }
    auto** vehicles = mw05::GetField<native::IVehicle**>(m_pNativePursuit, mw05::layout::PursuitPoliceVehicles);
    return GameMemory::IsReadable(vehicles, count * sizeof(*vehicles)) ? vehicles[index] : nullptr;
}

int IPursuitView::GetNumCopsDestroyed() const
{
    using Function = int(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        mw05::slot::PursuitDestroyedCopCount
    );
    return IsValid() && function ? function(m_pNativePursuit) : 0;
}

int IPursuitView::GetNumCopsRemainingInWave() const
{
    using Function = int(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        mw05::slot::PursuitHudUnitCount
    );
    return function ? function(m_pNativePursuit) : 0;
}

float IPursuitView::GetPursuitDuration() const
{
    using Function = float(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        mw05::slot::PursuitElapsedSeconds
    );
    return function ? function(m_pNativePursuit) : 0.0f;
}

bool IPursuitView::ReadOutcomeStatistics(float& duration, int& destroyedCops) const
{
    duration = -1.0f;
    destroyedCops = -1;
    using Duration = float(NFSMOD_THISCALL*)(native::IPursuit*);
    using Losses = int(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto time = GameMemory::GetExecutableVirtualFunction<Duration>(
        m_pNativePursuit,
        mw05::slot::PursuitElapsedSeconds
    );
    const auto losses = GameMemory::GetExecutableVirtualFunction<Losses>(
        m_pNativePursuit,
        mw05::slot::PursuitDestroyedCopCount
    );
    if (!IsValid() || !time || !losses)
    {
        return false;
    }
    duration = time(m_pNativePursuit);
    destroyedCops = losses(m_pNativePursuit);
    return true;
}

float IPursuitView::GetEvadeLevel() const
{
    using Function = float(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::GetEvadeLevel));
    return function ? function(m_pNativePursuit) : 0.0f;
}

float IPursuitView::GetCoolDownTimeRemaining() const
{
    using Function = float(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        mw05::slot::PursuitCooldownSecondsRemaining
    );
    return function ? function(m_pNativePursuit) : 0.0f;
}

float IPursuitView::GetCoolDownTimeRequired() const
{
    using Function = float(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::GetCoolDownTimeRequired));
    return function ? function(m_pNativePursuit) : 0.0f;
}

float IPursuitView::GetTimeToBackupSpawned() const
{
    using Function = float(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::GetTimeToBackupSpawned));
    return function ? function(m_pNativePursuit) : 0.0f;
}

bool IPursuitView::IsPerpInSight() const
{
    using Function = bool(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        mw05::slot::PursuitPerpInSight
    );
    return function && function(m_pNativePursuit);
}

float IPursuitView::GetArrestProgress() const
{
    using Function = float(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        mw05::slot::PursuitArrestProgress
    );
    return function ? function(m_pNativePursuit) : 0.0f;
}

bool IPursuitView::CanPursuitMeterShowBusted() const
{
    using Function = bool(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        mw05::slot::PursuitCanShowBusted
    );
    return function && function(m_pNativePursuit);
}

bool IPursuitView::IsPerpBusted() const
{
    using Function = bool(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        mw05::slot::PursuitIsPerpBusted
    );
    return function && function(m_pNativePursuit);
}

PursuitStatus IPursuitView::GetPursuitStatus() const
{
    using Function = int(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(m_pNativePursuit, mw05::slot::PursuitStatus);
    if (!function)
    {
        return PursuitStatus::Unknown;
    }
    const int value = function(m_pNativePursuit);
    return value >= static_cast<int>(PursuitStatus::InitialChase) && value <= static_cast<int>(PursuitStatus::Evaded)
               ? static_cast<PursuitStatus>(value)
               : PursuitStatus::Unknown;
}

bool IPursuitView::IsInCooldown() const
{
    return GetPursuitStatus() == PursuitStatus::Cooldown;
}

bool IPursuitView::ShouldEnd() const
{
    using Function = bool(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::ShouldEnd));
    return function && function(m_pNativePursuit);
}

bool IPursuitView::AddVehicle(native::IVehicle* pVehicle) const
{
    using Function = bool(NFSMOD_THISCALL*)(native::IPursuit*, native::IVehicle*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::AddVehicle));
    return function && pVehicle && function(m_pNativePursuit, pVehicle);
}

bool IPursuitView::RemoveVehicle(native::IVehicle* pVehicle) const
{
    using Function = bool(NFSMOD_THISCALL*)(native::IPursuit*, native::IVehicle*);
    const auto function = GameMemory::GetVirtualFunction<Function>(m_pNativePursuit, mw05::slot::PursuitRemoveVehicle);
    return function && pVehicle && function(m_pNativePursuit, pVehicle);
}

bool IPursuitView::AddRoadBlock(native::IRoadBlock* pRoadBlock) const
{
    using Function = void(NFSMOD_THISCALL*)(native::IPursuit*, native::IRoadBlock*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::AddRoadBlock));
    if (!function || !pRoadBlock)
    {
        return false;
    }
    function(m_pNativePursuit, pRoadBlock);
    return true;
}

int IPursuitView::RequestRoadBlock() const
{
    using Function = int(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::RequestRoadBlock));
    return function ? function(m_pNativePursuit) : 0;
}

bool IPursuitView::CanRequestEquipmentRoadblocks()
{
    using Layout = mw05::abi::Pursuit;
    return GameMemory::MatchesCode(Layout::RoadblockGetter, Layout::RoadblockSignature) &&
        GameMemory::MatchesCode(Layout::ManagerRoadblockRequestCall, Layout::ManagerRoadblockRequestSignature) &&
        GameMemory::MatchesCode(Layout::ManagerRoadblockPlacementCall, Layout::ManagerRoadblockPlacementSignature) &&
        GameMemory::MatchesCode(Layout::RoadblockPendingGetter, Layout::RoadblockPendingSignature) &&
        GameMemory::MatchesCode(Layout::RoadblockCountGetter, Layout::RoadblockCountSignature) &&
        GameMemory::MatchesCode(Layout::RequestPendingRead, Layout::RequestPendingReadSignature);
}

bool IPursuitView::ReadRoadblockState(bool& active, bool& pending, int& deployed) const
{
    using Layout = mw05::abi::Pursuit;
    if (!IsValid() || !GameMemory::MatchesCode(Layout::RoadblockGetter, Layout::RoadblockSignature) ||
        !GameMemory::MatchesCode(Layout::RoadblockPendingGetter, Layout::RoadblockPendingSignature) ||
        !GameMemory::MatchesCode(Layout::RoadblockCountGetter, Layout::RoadblockCountSignature)) return false;
    using GetBlock = native::IRoadBlock*(NFSMOD_THISCALL*)(native::IPursuit*);
    using GetPending = bool(NFSMOD_THISCALL*)(native::IPursuit*);
    using GetCount = int(NFSMOD_THISCALL*)(native::IPursuit*);
    active = reinterpret_cast<GetBlock>(GameMemory::Rebase(Layout::RoadblockGetter))(m_pNativePursuit) != nullptr;
    pending = reinterpret_cast<GetPending>(GameMemory::Rebase(Layout::RoadblockPendingGetter))(m_pNativePursuit);
    deployed = reinterpret_cast<GetCount>(GameMemory::Rebase(Layout::RoadblockCountGetter))(m_pNativePursuit);
    return deployed >= 0;
}

bool IPursuitView::BeginEquipmentRoadblockRequest() const
{
    bool active = false, pending = false;
    int deployed = 0;
    const auto manager = CAICopManager::Get();
    if (!CanRequestEquipmentRoadblocks() || !manager.IsValid() || manager.GetSupportRequestPursuit() ||
        !ReadRoadblockState(active, pending, deployed) || active || pending) return false;
    // This is the next-request flag consumed by RequestRoadBlock, not a
    // spawn command. Arm the explicit player request; the manager still runs
    // the native Heat, timer and active-block checks at 4194B4..41951F.
    // Calling RequestRoadBlock here would race its normal per-frame poll and
    // discard its return value (4), which only the manager can consume safely.
    mw05::GetField<std::uint8_t>(m_pNativePursuit, mw05::layout::PursuitNextRoadblockRequest) = 1;
    return true;
}

bool IPursuitView::CancelEquipmentRoadblockRequest() const
{
    bool active = false, pending = false;
    int deployed = 0;
    const auto manager = CAICopManager::Get();
    if (!manager.IsValid() || !ReadRoadblockState(active, pending, deployed) || active) return false;
    // Only called by the owner of a request admitted from an empty state.
    // Native placement is synchronous in the manager update (43EC35); its
    // failed attempt retains +BC for retry, so clear that queue as well.
    manager.ClearSupportRequestIf(m_pNativePursuit);
    mw05::GetField<std::uint8_t>(m_pNativePursuit, mw05::layout::PursuitNextRoadblockRequest) = 0;
    return true;
}

native::GroundSupportRequest* IPursuitView::RequestGroundSupport() const
{
    using Function = native::GroundSupportRequest*(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::RequestGroundSupport));
    return function ? function(m_pNativePursuit) : nullptr;
}

void IPursuitView::ClearGroundSupportRequest() const
{
    using Function = void(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::ClearGroundSupportRequest));
    if (function)
    {
        function(m_pNativePursuit);
    }
}

void IPursuitView::EndCurrentFormation() const
{
    using Function = void(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::EndCurrentFormation));
    if (function)
    {
        function(m_pNativePursuit);
    }
}

void IPursuitView::BailPursuit() const
{
    using Function = void(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::BailPursuit));
    if (function)
    {
        function(m_pNativePursuit);
    }
}

void IPursuitView::EndPursuitEnteringSafehouse() const
{
    using Function = void(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::EndPursuitEnteringSafehouse));
    if (function)
    {
        function(m_pNativePursuit);
    }
}

void IPursuitView::LockInPursuitAttribs() const
{
    using Function = void(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::LockInPursuitAttribs));
    if (function)
    {
        function(m_pNativePursuit);
    }
}

native::Attrib::Gen::pursuitlevels* IPursuitView::GetPursuitLevelAttrib() const
{
    using Function = native::Attrib::Gen::pursuitlevels*(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::GetPursuitLevelAttrib));
    return function ? function(m_pNativePursuit) : nullptr;
}

bool IPursuitView::IsPlayerPursuit() const
{
    using Function = bool(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::IsPlayerPursuit));
    return function && function(m_pNativePursuit);
}

void IPursuitView::SetBustedTimerToZero() const
{
    using Function = void(NFSMOD_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::abi::IPursuitSlot::SetBustedTimerToZero));
    if (function)
    {
        function(m_pNativePursuit);
    }
}

bool IPursuitView::ReportPerpSighted() const
{
    if (!IsValid() || !GameMemory::IsReadable(
            m_pNativePursuit,
            mw05::layout::PursuitTimeSinceAnyCopSawPerp + sizeof(float)
        ))
    {
        return false;
    }

    mw05::GetField<std::uint8_t>(m_pNativePursuit, mw05::layout::PursuitPerpInSight) = 1u;
    mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitHiddenZoneTime) = 0.0f;
    mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitTimeSinceAnyCopSawPerp) = 0.0f;

    native::AITarget* target = GetTarget().GetNativeObject();
    if (GameMemory::IsReadable(target, mw05::layout::PursuitTargetPosition + sizeof(Vector3)))
    {
        std::memcpy(
            reinterpret_cast<std::uint8_t*>(m_pNativePursuit) + mw05::layout::PursuitLastKnownLocation,
            reinterpret_cast<const std::uint8_t*>(target) + mw05::layout::PursuitTargetPosition,
            sizeof(Vector3)
        );
    }
    return true;
}

bool IPursuitView::RestoreActiveChase() const
{
    if (!IsValid() || GetPursuitStatus() != PursuitStatus::Cooldown || !GameMemory::IsReadable(
            m_pNativePursuit,
            mw05::layout::PursuitState + sizeof(int)
        ))
    {
        return false;
    }

    // These are the three pursuit-interface writes made by the supported
    // build's native active transition at 0x444C47..0x444C59. Keeping the
    // transaction together is
    // important: SoundAI reads PursuitState, while the HUD consumes the two
    // cooldown presentation fields.
    mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitMeterModeTimer) = 0.0f;
    mw05::GetField<std::uint8_t>(m_pNativePursuit, mw05::layout::PursuitCooldownMeterDisplayed) = 0u;
    mw05::GetField<int>(m_pNativePursuit, mw05::layout::PursuitState) = static_cast<int>(PursuitStatus::InitialChase);
    return true;
}

bool IPursuitView::ReadRuntimeState(PursuitRuntimeState& state) const
{
    if (!IsValid() || !GameMemory::IsReadable(m_pNativePursuit, mw05::layout::PursuitEnterSafehouseOnDone + 1u))
    {
        return false;
    }

    state = {};
    state.status = GetPursuitStatus();
    state.target = GetTarget().GetNativeObject();
    state.targetSimable = GetTargetSimable();
    state.currentLevel = mw05::GetField<int>(m_pNativePursuit, mw05::layout::PursuitCurrentLevel);
    state.copCount = GetNumCops();
    state.fullyEngagedCopCount = mw05::GetField<int>(m_pNativePursuit, mw05::layout::PursuitFullyEngagedCopCount);
    state.helicopterSpawnCount = mw05::GetField<int>(m_pNativePursuit, mw05::layout::PursuitHelicopterSpawns);
    state.copsNeeded = mw05::GetField<int>(m_pNativePursuit, mw05::layout::PursuitCopsNeeded);
    state.copsRequiredToEvade = mw05::GetField<int>(m_pNativePursuit, mw05::layout::PursuitCopsRequiredToEvade);
    state.fullyEngagedCopsEvaded = mw05::GetField<int>(m_pNativePursuit, mw05::layout::PursuitFullyEngagedCopsEvaded);
    state.copsToTriggerBackup = mw05::GetField<int>(m_pNativePursuit, mw05::layout::PursuitCopsToTriggerBackup);
    state.spawnCopTimer = mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitSpawnCopTimer);
    state.baseHeat = mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitBaseHeat);
    state.maximumHeat = mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitMaximumHeat);
    state.heatScale = mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitHeatScale);
    state.pursuitDuration = GetPursuitDuration();
    state.evadeLevel = GetEvadeLevel();
    state.cooldownRemaining = GetCoolDownTimeRemaining();
    state.cooldownRequired = GetCoolDownTimeRequired();
    state.pursuitMeter = mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitMeter);
    state.bustedTimer = mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitBustedTimer);
    state.bustedIncrement = mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitBustedIncrement);
    state.backupCountdown = GetTimeToBackupSpawned();
    state.minimumDistanceToTarget = mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitMinimumDistanceToTarget);
    state.hiddenZoneTime = mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitHiddenZoneTime);
    state.timeSinceAnyCopSawPerp = mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitTimeSinceAnyCopSawPerp);
    std::memcpy(
        state.lastKnownLocation,
        reinterpret_cast<const std::uint8_t*>(m_pNativePursuit) + mw05::layout::PursuitLastKnownLocation,
        sizeof(state.lastKnownLocation)
    );
    state.perpInSight = IsPerpInSight();
    state.perpBusted = IsPerpBusted();
    state.bailed = mw05::GetField<std::uint8_t>(m_pNativePursuit, mw05::layout::PursuitIsBailed) != 0;
    state.collapseActive = mw05::GetField<std::uint8_t>(m_pNativePursuit, mw05::layout::PursuitCollapseActive) != 0;
    state.enterSafehouseOnDone = mw05::GetField<std::uint8_t>(
                                     m_pNativePursuit,
                                     mw05::layout::PursuitEnterSafehouseOnDone
                                 ) != 0;
    return true;
}

bool IPursuitView::SetHeatRange(float minimum, float maximum) const
{
    if (!IsValid() || !GameMemory::IsReadable(m_pNativePursuit, mw05::layout::PursuitMaximumHeat + sizeof(float)) || !
        std::isfinite(minimum) || !std::isfinite(maximum) || minimum < 1.0f || maximum < minimum)
    {
        return false;
    }
    // 0x443DC3..0x443DE7 clamps the incremented target heat to these
    // IPursuit-relative bounds before invoking IPerpetrator::SetHeat.
    mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitBaseHeat) = minimum;
    mw05::GetField<float>(m_pNativePursuit, mw05::layout::PursuitMaximumHeat) = maximum;
    return true;
}

void* IPursuitView::GetMethodAddress(mw05::abi::IPursuitSlot method) const
{
    const auto slot = static_cast<std::size_t>(method);
    if (!IsValid() || slot >= static_cast<std::size_t>(mw05::abi::IPursuitSlot::Count))
    {
        return nullptr;
    }
    const auto function = GameMemory::GetVirtualFunction<void*>(m_pNativePursuit, slot);
    return GameMemory::IsExecutableAddress(function) ? function : nullptr;
}
} // namespace cpa::nfs
