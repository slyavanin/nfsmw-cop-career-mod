#include "platform/mw05/pursuit.hpp"
#include "pursuit/pursuit.hpp"
#include "pursuit/cop_manager.hpp"
#include "core/vector3.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
IPursuitView::IPursuitView(NativeType* pNativePursuit) :
    m_pNativePursuit(pNativePursuit)
{
}

bool IPursuitView::IsValid() const
{
    return GameMemory::IsReadable(m_pNativePursuit) && *reinterpret_cast<void**>(m_pNativePursuit) == reinterpret_cast<
               void*>(GameMemory::Rebase(game::address::vtable::PursuitInterface));
}

IPursuitView::NativeType* IPursuitView::GetNativeObject() const
{
    return IsValid() ? m_pNativePursuit : nullptr;
}

CAITarget IPursuitView::GetTarget() const
{
    using Function = native::AITarget*(CPA_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetVirtualFunction<Function>(m_pNativePursuit, game::slot::PursuitTarget);
    return CAITarget(function ? function(m_pNativePursuit) : nullptr);
}

PursuitDiagnosticState IPursuitView::GetDiagnosticState() const
{
    PursuitDiagnosticState state{};
    if (!IsValid())
    {
        return state;
    }
    if (GameMemory::IsReadable(m_pNativePursuit, game::layout::PursuitCooldownSecondsRemaining + sizeof(float)))
    {
        state.participantsReadable = true;
        state.participantCount = game::GetField<int>(m_pNativePursuit, game::layout::PursuitNativePoliceCount);
        state.cooldownSecondsRemaining =
            game::GetField<float>(m_pNativePursuit, game::layout::PursuitCooldownSecondsRemaining);
    }
    if (GameMemory::IsReadable(m_pNativePursuit, game::layout::PursuitPerpInSight + sizeof(std::uint8_t)))
    {
        state.perpInSight = game::GetField<std::uint8_t>(m_pNativePursuit, game::layout::PursuitPerpInSight) ? 1 : 0;
    }
    return state;
}

PursuitTakedownDetails IPursuitView::GetTakedownDetails() const
{
    if (!IsValid()
        || !GameMemory::IsReadable(
            m_pNativePursuit, game::layout::PursuitRecentCopDestroyedType + sizeof(std::uint32_t)))
    {
        return {};
    }
    return {
        game::GetField<std::uint32_t>(m_pNativePursuit, game::layout::PursuitRecentCopDestroyedType),
        game::GetField<int>(m_pNativePursuit, game::layout::PursuitCopDestroyedBonusMultiplier),
        game::GetField<int>(m_pNativePursuit, game::layout::PursuitRecentCopDestroyedRepPoints)};
}

NFSPluginSDK::MW05::ISimable* IPursuitView::GetTargetSimable() const
{
    return GetTarget().GetSimable();
}

PursuitFormation IPursuitView::GetFormationType() const
{
    // StrategyFlow reads IPursuit +68h at 71A5BB, then passes the result
    // directly to EAXCop +A0h (RollingStrategy_InitStrategy) at 71A5FE.

    const auto method = GetMethodAddress(mw05::IPursuitSlot::GetFormationType);
    if (!IsValid() || reinterpret_cast<std::uintptr_t>(method) != GameMemory::Rebase(
            game::address::function::PursuitFormationType
        ) || !GameMemory::MatchesCode(
            game::address::function::PursuitFormationType,
            game::mw05::Pursuit::FormationTypeSignature
        ))
    {
        return PursuitFormation::None;
    }
    using Function = int(CPA_THISCALL*)(native::IPursuit*);
    const int value = reinterpret_cast<Function>(method)(m_pNativePursuit);
    return value >= static_cast<int>(PursuitFormation::None) && value <= static_cast<int>(
               PursuitFormation::StaggerFollow)
               ? static_cast<PursuitFormation>(value)
               : PursuitFormation::None;
}

bool IPursuitView::IsCollapseActive() const
{
    const auto method = GetMethodAddress(mw05::IPursuitSlot::IsCollapseActive);
    if (!IsValid() || reinterpret_cast<std::uintptr_t>(method) != GameMemory::Rebase(
            game::address::function::PursuitCollapseActive
        ) || !GameMemory::MatchesCode(
            game::address::function::PursuitCollapseActive,
            game::mw05::Pursuit::CollapseActiveSignature
        ))
    {
        return false;
    }
    return reinterpret_cast<bool(CPA_THISCALL*)(native::IPursuit*)>(method)(m_pNativePursuit);
}

int IPursuitView::GetNumCops() const
{
    using Function = int(CPA_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        game::slot::PursuitCopCount
    );
    return function ? function(m_pNativePursuit) : 0;
}

native::IVehicle* IPursuitView::GetCopVehicle(int index) const
{
    if (!IsValid() || !GameMemory::IsReadable(m_pNativePursuit, game::layout::PursuitNativePoliceCount + sizeof(int)))
    {
        return nullptr;
    }
    const int count = game::GetField<const int>(m_pNativePursuit, game::layout::PursuitNativePoliceCount);
    if (count < 0 || count > game::layout::PursuitPoliceCapacity || index < 0 || index >= count)
    {
        return nullptr;
    }
    auto** vehicles = game::GetField<native::IVehicle**>(m_pNativePursuit, game::layout::PursuitPoliceVehicles);
    return GameMemory::IsReadable(vehicles, count * sizeof(*vehicles)) ? vehicles[index] : nullptr;
}

int IPursuitView::GetNumCopsDestroyed() const
{
    using Function = int(CPA_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        game::slot::PursuitDestroyedCopCount
    );
    return IsValid() && function ? function(m_pNativePursuit) : 0;
}

int IPursuitView::GetNumCopsRemainingInWave() const
{
    using Function = int(CPA_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        game::slot::PursuitHudUnitCount
    );
    return function ? function(m_pNativePursuit) : 0;
}

float IPursuitView::GetPursuitDuration() const
{
    using Function = float(CPA_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        game::slot::PursuitElapsedSeconds
    );
    return function ? function(m_pNativePursuit) : 0.0f;
}

bool IPursuitView::ReadOutcomeStatistics(float& duration, int& destroyedCops) const
{
    duration = -1.0f;
    destroyedCops = -1;
    using Duration = float(CPA_THISCALL*)(native::IPursuit*);
    using Losses = int(CPA_THISCALL*)(native::IPursuit*);
    const auto time = GameMemory::GetExecutableVirtualFunction<Duration>(
        m_pNativePursuit,
        game::slot::PursuitElapsedSeconds
    );
    const auto losses = GameMemory::GetExecutableVirtualFunction<Losses>(
        m_pNativePursuit,
        game::slot::PursuitDestroyedCopCount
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
    using Function = float(CPA_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::GetEvadeLevel));
    return function ? function(m_pNativePursuit) : 0.0f;
}

float IPursuitView::GetCoolDownTimeRemaining() const
{
    using Function = float(CPA_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        game::slot::PursuitCooldownSecondsRemaining
    );
    return function ? function(m_pNativePursuit) : 0.0f;
}

float IPursuitView::GetCoolDownTimeRequired() const
{
    using Function = float(CPA_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::GetCoolDownTimeRequired));
    return function ? function(m_pNativePursuit) : 0.0f;
}

float IPursuitView::GetTimeToBackupSpawned() const
{
    using Function = float(CPA_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::GetTimeToBackupSpawned));
    return function ? function(m_pNativePursuit) : 0.0f;
}

bool IPursuitView::IsPerpInSight() const
{
    using Function = bool(CPA_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        game::slot::PursuitPerpInSight
    );
    return function && function(m_pNativePursuit);
}

float IPursuitView::GetArrestProgress() const
{
    using Function = float(CPA_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        game::slot::PursuitArrestProgress
    );
    return function ? function(m_pNativePursuit) : 0.0f;
}

bool IPursuitView::CanPursuitMeterShowBusted() const
{
    using Function = bool(CPA_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        game::slot::PursuitCanShowBusted
    );
    return function && function(m_pNativePursuit);
}

bool IPursuitView::IsPerpBusted() const
{
    using Function = bool(CPA_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        m_pNativePursuit,
        game::slot::PursuitIsPerpBusted
    );
    return function && function(m_pNativePursuit);
}

PursuitStatus IPursuitView::GetPursuitStatus() const
{
    using Function = int(CPA_THISCALL*)(native::IPursuit*);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(m_pNativePursuit, game::slot::PursuitStatus);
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
    using Function = bool(CPA_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::ShouldEnd));
    return function && function(m_pNativePursuit);
}

bool IPursuitView::AddVehicle(native::IVehicle* pVehicle) const
{
    using Function = bool(CPA_THISCALL*)(native::IPursuit*, native::IVehicle*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::AddVehicle));
    return function && pVehicle && function(m_pNativePursuit, pVehicle);
}

bool IPursuitView::RemoveVehicle(native::IVehicle* pVehicle) const
{
    using Function = bool(CPA_THISCALL*)(native::IPursuit*, native::IVehicle*);
    const auto function = GameMemory::GetVirtualFunction<Function>(m_pNativePursuit, game::slot::PursuitRemoveVehicle);
    return function && pVehicle && function(m_pNativePursuit, pVehicle);
}

bool IPursuitView::AddRoadBlock(native::IRoadBlock* pRoadBlock) const
{
    using Function = void(CPA_THISCALL*)(native::IPursuit*, native::IRoadBlock*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::AddRoadBlock));
    if (!function || !pRoadBlock)
    {
        return false;
    }
    function(m_pNativePursuit, pRoadBlock);
    return true;
}

int IPursuitView::RequestRoadBlock() const
{
    using Function = int(CPA_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::RequestRoadBlock));
    return function ? function(m_pNativePursuit) : 0;
}

bool IPursuitView::CanRequestEquipmentRoadblocks()
{
    using Layout = game::mw05::Pursuit;
    return GameMemory::MatchesCode(Layout::RoadblockGetter, Layout::RoadblockSignature) &&
        GameMemory::MatchesCode(Layout::ManagerRoadblockRequestCall, Layout::ManagerRoadblockRequestSignature) &&
        GameMemory::MatchesCode(Layout::ManagerRoadblockPlacementCall, Layout::ManagerRoadblockPlacementSignature) &&
        GameMemory::MatchesCode(Layout::RoadblockPendingGetter, Layout::RoadblockPendingSignature) &&
        GameMemory::MatchesCode(Layout::RoadblockCountGetter, Layout::RoadblockCountSignature) &&
        GameMemory::MatchesCode(Layout::RequestPendingRead, Layout::RequestPendingReadSignature);
}

bool IPursuitView::ReadRoadblockState(bool& active, bool& pending, int& deployed) const
{
    using Layout = game::mw05::Pursuit;
    if (!IsValid() || !GameMemory::MatchesCode(Layout::RoadblockGetter, Layout::RoadblockSignature) ||
        !GameMemory::MatchesCode(Layout::RoadblockPendingGetter, Layout::RoadblockPendingSignature) ||
        !GameMemory::MatchesCode(Layout::RoadblockCountGetter, Layout::RoadblockCountSignature)) return false;
    using GetBlock = native::IRoadBlock*(CPA_THISCALL*)(native::IPursuit*);
    using GetPending = bool(CPA_THISCALL*)(native::IPursuit*);
    using GetCount = int(CPA_THISCALL*)(native::IPursuit*);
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
    game::GetField<std::uint8_t>(m_pNativePursuit, game::layout::PursuitNextRoadblockRequest) = 1;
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
    game::GetField<std::uint8_t>(m_pNativePursuit, game::layout::PursuitNextRoadblockRequest) = 0;
    return true;
}

native::GroundSupportRequest* IPursuitView::RequestGroundSupport() const
{
    using Function = native::GroundSupportRequest*(CPA_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::RequestGroundSupport));
    return function ? function(m_pNativePursuit) : nullptr;
}

void IPursuitView::ClearGroundSupportRequest() const
{
    using Function = void(CPA_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::ClearGroundSupportRequest));
    if (function)
    {
        function(m_pNativePursuit);
    }
}

void IPursuitView::EndCurrentFormation() const
{
    using Function = void(CPA_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::EndCurrentFormation));
    if (function)
    {
        function(m_pNativePursuit);
    }
}

void IPursuitView::BailPursuit() const
{
    using Function = void(CPA_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::BailPursuit));
    if (function)
    {
        function(m_pNativePursuit);
    }
}

void IPursuitView::EndPursuitEnteringSafehouse() const
{
    using Function = void(CPA_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::EndPursuitEnteringSafehouse));
    if (function)
    {
        function(m_pNativePursuit);
    }
}

void IPursuitView::LockInPursuitAttribs() const
{
    using Function = void(CPA_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::LockInPursuitAttribs));
    if (function)
    {
        function(m_pNativePursuit);
    }
}

native::Attrib::Gen::pursuitlevels* IPursuitView::GetPursuitLevelAttrib() const
{
    using Function = native::Attrib::Gen::pursuitlevels*(CPA_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::GetPursuitLevelAttrib));
    return function ? function(m_pNativePursuit) : nullptr;
}

bool IPursuitView::IsPlayerPursuit() const
{
    using Function = bool(CPA_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::IsPlayerPursuit));
    return function && function(m_pNativePursuit);
}

void IPursuitView::SetBustedTimerToZero() const
{
    using Function = void(CPA_THISCALL*)(native::IPursuit*);
    const auto function = reinterpret_cast<Function>(GetMethodAddress(mw05::IPursuitSlot::SetBustedTimerToZero));
    if (function)
    {
        function(m_pNativePursuit);
    }
}

bool IPursuitView::ReportPerpSighted() const
{
    if (!IsValid() || !GameMemory::IsReadable(
            m_pNativePursuit,
            game::layout::PursuitTimeSinceAnyCopSawPerp + sizeof(float)
        ))
    {
        return false;
    }

    game::GetField<std::uint8_t>(m_pNativePursuit, game::layout::PursuitPerpInSight) = 1u;
    game::GetField<float>(m_pNativePursuit, game::layout::PursuitHiddenZoneTime) = 0.0f;
    game::GetField<float>(m_pNativePursuit, game::layout::PursuitTimeSinceAnyCopSawPerp) = 0.0f;

    native::AITarget* target = GetTarget().GetNativeObject();
    if (GameMemory::IsReadable(target, game::layout::PursuitTargetPosition + sizeof(Vector3)))
    {
        std::memcpy(
            reinterpret_cast<std::uint8_t*>(m_pNativePursuit) + game::layout::PursuitLastKnownLocation,
            reinterpret_cast<const std::uint8_t*>(target) + game::layout::PursuitTargetPosition,
            sizeof(Vector3)
        );
    }
    return true;
}

bool IPursuitView::RestoreActiveChase() const
{
    if (!IsValid() || GetPursuitStatus() != PursuitStatus::Cooldown || !GameMemory::IsReadable(
            m_pNativePursuit,
            game::layout::PursuitState + sizeof(int)
        ))
    {
        return false;
    }

    // These are the three pursuit-interface writes made by the supported
    // build's native active transition at 0x444C47..0x444C59. Keeping the
    // transaction together is
    // important: SoundAI reads PursuitState, while the HUD consumes the two
    // cooldown presentation fields.
    game::GetField<float>(m_pNativePursuit, game::layout::PursuitMeterModeTimer) = 0.0f;
    game::GetField<std::uint8_t>(m_pNativePursuit, game::layout::PursuitCooldownMeterDisplayed) = 0u;
    game::GetField<int>(m_pNativePursuit, game::layout::PursuitState) = static_cast<int>(PursuitStatus::InitialChase);
    return true;
}

bool IPursuitView::ReadRuntimeState(PursuitRuntimeState& state) const
{
    if (!IsValid() || !GameMemory::IsReadable(m_pNativePursuit, game::layout::PursuitEnterSafehouseOnDone + 1u))
    {
        return false;
    }

    state = {};
    state.status = GetPursuitStatus();
    state.target = GetTarget().GetNativeObject();
    state.targetSimable = GetTargetSimable();
    state.currentLevel = game::GetField<int>(m_pNativePursuit, game::layout::PursuitCurrentLevel);
    state.copCount = GetNumCops();
    state.fullyEngagedCopCount = game::GetField<int>(m_pNativePursuit, game::layout::PursuitFullyEngagedCopCount);
    state.helicopterSpawnCount = game::GetField<int>(m_pNativePursuit, game::layout::PursuitHelicopterSpawns);
    state.copsNeeded = game::GetField<int>(m_pNativePursuit, game::layout::PursuitCopsNeeded);
    state.copsRequiredToEvade = game::GetField<int>(m_pNativePursuit, game::layout::PursuitCopsRequiredToEvade);
    state.fullyEngagedCopsEvaded = game::GetField<int>(m_pNativePursuit, game::layout::PursuitFullyEngagedCopsEvaded);
    state.copsToTriggerBackup = game::GetField<int>(m_pNativePursuit, game::layout::PursuitCopsToTriggerBackup);
    state.spawnCopTimer = game::GetField<float>(m_pNativePursuit, game::layout::PursuitSpawnCopTimer);
    state.baseHeat = game::GetField<float>(m_pNativePursuit, game::layout::PursuitBaseHeat);
    state.maximumHeat = game::GetField<float>(m_pNativePursuit, game::layout::PursuitMaximumHeat);
    state.heatScale = game::GetField<float>(m_pNativePursuit, game::layout::PursuitHeatScale);
    state.pursuitDuration = GetPursuitDuration();
    state.evadeLevel = GetEvadeLevel();
    state.cooldownRemaining = GetCoolDownTimeRemaining();
    state.cooldownRequired = GetCoolDownTimeRequired();
    state.pursuitMeter = game::GetField<float>(m_pNativePursuit, game::layout::PursuitMeter);
    state.bustedTimer = game::GetField<float>(m_pNativePursuit, game::layout::PursuitBustedTimer);
    state.bustedIncrement = game::GetField<float>(m_pNativePursuit, game::layout::PursuitBustedIncrement);
    state.backupCountdown = GetTimeToBackupSpawned();
    state.minimumDistanceToTarget = game::GetField<float>(m_pNativePursuit, game::layout::PursuitMinimumDistanceToTarget);
    state.hiddenZoneTime = game::GetField<float>(m_pNativePursuit, game::layout::PursuitHiddenZoneTime);
    state.timeSinceAnyCopSawPerp = game::GetField<float>(m_pNativePursuit, game::layout::PursuitTimeSinceAnyCopSawPerp);
    std::memcpy(
        state.lastKnownLocation,
        reinterpret_cast<const std::uint8_t*>(m_pNativePursuit) + game::layout::PursuitLastKnownLocation,
        sizeof(state.lastKnownLocation)
    );
    state.perpInSight = IsPerpInSight();
    state.perpBusted = IsPerpBusted();
    state.bailed = game::GetField<std::uint8_t>(m_pNativePursuit, game::layout::PursuitIsBailed) != 0;
    state.collapseActive = game::GetField<std::uint8_t>(m_pNativePursuit, game::layout::PursuitCollapseActive) != 0;
    state.enterSafehouseOnDone = game::GetField<std::uint8_t>(
                                     m_pNativePursuit,
                                     game::layout::PursuitEnterSafehouseOnDone
                                 ) != 0;
    return true;
}

bool IPursuitView::SetHeatRange(float minimum, float maximum) const
{
    if (!IsValid() || !GameMemory::IsReadable(m_pNativePursuit, game::layout::PursuitMaximumHeat + sizeof(float)) || !
        std::isfinite(minimum) || !std::isfinite(maximum) || minimum < 1.0f || maximum < minimum)
    {
        return false;
    }
    // 0x443DC3..0x443DE7 clamps the incremented target heat to these
    // IPursuit-relative bounds before invoking IPerpetrator::SetHeat.
    game::GetField<float>(m_pNativePursuit, game::layout::PursuitBaseHeat) = minimum;
    game::GetField<float>(m_pNativePursuit, game::layout::PursuitMaximumHeat) = maximum;
    return true;
}

void* IPursuitView::GetMethodAddress(mw05::IPursuitSlot method) const
{
    const auto slot = static_cast<std::size_t>(method);
    if (!IsValid() || slot >= static_cast<std::size_t>(mw05::IPursuitSlot::Count))
    {
        return nullptr;
    }
    const auto function = GameMemory::GetVirtualFunction<void*>(m_pNativePursuit, slot);
    return GameMemory::IsExecutableAddress(function) ? function : nullptr;
}
} // namespace cpa::nfs
