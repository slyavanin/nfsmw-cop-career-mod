#include "nfs/pursuit.hpp"
#include "core/vector3.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"

namespace cpa::nfs {

AITargetView::AITargetView(void* pNativeTarget)
    : m_pNativeTarget(pNativeTarget)
{
}

bool AITargetView::IsValid() const {
    return GameMemory::IsReadable(
        m_pNativeTarget,
        game::layout::PursuitTargetActive +
            sizeof(std::uint8_t));
}

AITargetView::NativeType* AITargetView::GetNativeObject() const {
    return IsValid() ? static_cast<NativeType*>(m_pNativeTarget) : nullptr;
}

void* AITargetView::GetSimable() const {
    if (!GameMemory::IsReadable(
            m_pNativeTarget,
            game::layout::PursuitTargetSimable + sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(m_pNativeTarget) +
        game::layout::PursuitTargetSimable);
}

bool AITargetView::IsActive() const {
    return IsValid() &&
        game::Field<std::uint8_t>(
            m_pNativeTarget,
            game::layout::PursuitTargetActive) != 0;
}

void AITargetView::Acquire(void* pSimable) const {
    if (!IsValid() || !pSimable ||
        GetSimable() == pSimable) {
        return;
    }
    using Function = void(CPA_THISCALL*)(void*, void*);
    const auto function = reinterpret_cast<Function>(
        GameMemory::Rebase(
            game::address::function::AcquirePursuitTarget));
    if (GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(function))) {
        function(m_pNativeTarget, pSimable);
    }
}

void AITargetView::Clear() const {
    if (!IsValid()) {
        return;
    }
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GameMemory::Rebase(
            game::address::function::ClearPursuitTarget));
    if (GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(function))) {
        function(m_pNativeTarget);
    }
}

IPursuitView::IPursuitView(void* pNativePursuit)
    : m_pNativePursuit(pNativePursuit)
{
}

bool IPursuitView::IsValid() const {
    return GameMemory::IsReadable(m_pNativePursuit) &&
        *reinterpret_cast<void**>(m_pNativePursuit) ==
            reinterpret_cast<void*>(
                GameMemory::Rebase(
                    game::address::vtable::PursuitInterface));
}

bool IPursuitView::SetHeatRange(float minimum, float maximum) const {
    if (!IsValid() ||
        !GameMemory::IsReadable(
            m_pNativePursuit,
            game::layout::PursuitMaximumHeat + sizeof(float)) ||
        !std::isfinite(minimum) || !std::isfinite(maximum) ||
        minimum < 1.0f || maximum < minimum) {
        return false;
    }
    // 0x443DC3..0x443DE7 clamps the incremented target heat to these
    // IPursuit-relative bounds before invoking IPerpetrator::SetHeat.
    game::Field<float>(
        m_pNativePursuit, game::layout::PursuitBaseHeat) = minimum;
    game::Field<float>(
        m_pNativePursuit, game::layout::PursuitMaximumHeat) = maximum;
    return true;
}

IPursuitView::NativeType* IPursuitView::GetNativeObject() const {
    return IsValid() ? static_cast<NativeType*>(m_pNativePursuit) : nullptr;
}

void* IPursuitView::GetMethodAddress(mw05::IPursuitSlot method) const {
    const auto slot = static_cast<std::size_t>(method);
    if (!IsValid() ||
        slot >= static_cast<std::size_t>(mw05::IPursuitSlot::Count)) {
        return nullptr;
    }
    const auto function = GameMemory::VirtualFunction<void*>(
        m_pNativePursuit, slot);
    return GameMemory::IsExecutableAddress(function)
        ? function
        : nullptr;
}

AITargetView IPursuitView::GetTarget() const {
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitTarget);
    return AITargetView(function
        ? function(m_pNativePursuit)
        : nullptr);
}

void* IPursuitView::GetTargetSimable() const {
    return GetTarget().GetSimable();
}

int IPursuitView::GetNumCops() const {
    using Function = int(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitCopCount);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(m_pNativePursuit)
        : 0;
}

int IPursuitView::GetNumCopsRemainingInWave() const {
    using Function = int(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitHudUnitCount);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(m_pNativePursuit)
        : 0;
}

float IPursuitView::GetPursuitDuration() const {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit,
        game::slot::PursuitElapsedSeconds);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(m_pNativePursuit)
        : 0.0f;
}

float IPursuitView::GetEvadeLevel() const {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(mw05::IPursuitSlot::GetEvadeLevel));
    return function ? function(m_pNativePursuit) : 0.0f;
}

float IPursuitView::GetCoolDownTimeRemaining() const {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit,
        game::slot::PursuitCooldownSecondsRemaining);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(m_pNativePursuit)
        : 0.0f;
}

float IPursuitView::GetCoolDownTimeRequired() const {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(
            mw05::IPursuitSlot::GetCoolDownTimeRequired));
    return function ? function(m_pNativePursuit) : 0.0f;
}

float IPursuitView::GetTimeToBackupSpawned() const {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(
            mw05::IPursuitSlot::GetTimeToBackupSpawned));
    return function ? function(m_pNativePursuit) : 0.0f;
}

bool IPursuitView::IsPerpInSight() const {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitPerpInSight);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)) &&
           function(m_pNativePursuit);
}

float IPursuitView::GetArrestProgress() const {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitArrestProgress);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(m_pNativePursuit)
        : 0.0f;
}

bool IPursuitView::PursuitMeterCanShowBusted() const {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitCanShowBusted);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)) &&
           function(m_pNativePursuit);
}

bool IPursuitView::IsPerpBusted() const {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitIsPerpBusted);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)) &&
           function(m_pNativePursuit);
}

PursuitStatus IPursuitView::GetPursuitStatus() const {
    using Function = int(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitStatus);
    if (!function ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))) {
        return PursuitStatus::Unknown;
    }
    const int value = function(m_pNativePursuit);
    return value >= static_cast<int>(PursuitStatus::InitialChase) &&
                   value <= static_cast<int>(PursuitStatus::Evaded)
        ? static_cast<PursuitStatus>(value)
        : PursuitStatus::Unknown;
}

bool IPursuitView::IsInCooldown() const {
    return GetPursuitStatus() ==
        PursuitStatus::Cooldown;
}

bool IPursuitView::ShouldEnd() const {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(mw05::IPursuitSlot::ShouldEnd));
    return function && function(m_pNativePursuit);
}

bool IPursuitView::AddVehicle(void* pVehicle) const {
    using Function = bool(CPA_THISCALL*)(void*, void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(mw05::IPursuitSlot::AddVehicle));
    return function && pVehicle &&
        function(m_pNativePursuit, pVehicle);
}

bool IPursuitView::RemoveVehicle(void* pVehicle) const {
    using Function = bool(CPA_THISCALL*)(void*, void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitRemoveVehicle);
    return function && pVehicle &&
        function(m_pNativePursuit, pVehicle);
}

bool IPursuitView::AddRoadBlock(void* pRoadBlock) const {
    using Function = void(CPA_THISCALL*)(void*, void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(mw05::IPursuitSlot::AddRoadBlock));
    if (!function || !pRoadBlock) return false;
    function(m_pNativePursuit, pRoadBlock);
    return true;
}

int IPursuitView::RequestRoadBlock() const {
    using Function = int(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(mw05::IPursuitSlot::RequestRoadBlock));
    return function ? function(m_pNativePursuit) : 0;
}

void* IPursuitView::RequestGroundSupport() const {
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(mw05::IPursuitSlot::RequestGroundSupport));
    return function ? function(m_pNativePursuit) : nullptr;
}

void IPursuitView::ClearGroundSupportRequest() const {
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(
            mw05::IPursuitSlot::ClearGroundSupportRequest));
    if (function) function(m_pNativePursuit);
}

void IPursuitView::EndCurrentFormation() const {
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(mw05::IPursuitSlot::EndCurrentFormation));
    if (function) function(m_pNativePursuit);
}

void IPursuitView::BailPursuit() const {
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(mw05::IPursuitSlot::BailPursuit));
    if (function) function(m_pNativePursuit);
}

void IPursuitView::EndPursuitEnteringSafehouse() const {
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(
            mw05::IPursuitSlot::EndPursuitEnteringSafehouse));
    if (function) function(m_pNativePursuit);
}

void IPursuitView::LockInPursuitAttribs() const {
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(mw05::IPursuitSlot::LockInPursuitAttribs));
    if (function) function(m_pNativePursuit);
}

void IPursuitView::SetBustedTimerToZero() const {
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(mw05::IPursuitSlot::SetBustedTimerToZero));
    if (function) function(m_pNativePursuit);
}

bool IPursuitView::ReportPerpSighted() const {
    if (!IsValid() ||
        !GameMemory::IsReadable(
            m_pNativePursuit,
            game::layout::PursuitTimeSinceAnyCopSawPerp +
                sizeof(float))) {
        return false;
    }

    game::Field<std::uint8_t>(
        m_pNativePursuit,
        game::layout::PursuitPerpInSight) = 1u;
    game::Field<float>(
        m_pNativePursuit,
        game::layout::PursuitHiddenZoneTime) = 0.0f;
    game::Field<float>(
        m_pNativePursuit,
        game::layout::PursuitTimeSinceAnyCopSawPerp) = 0.0f;

    void* target = GetTarget().GetNativeObject();
    if (GameMemory::IsReadable(
            target,
            game::layout::PursuitTargetPosition +
                sizeof(Vector3))) {
        std::memcpy(
            static_cast<std::uint8_t*>(m_pNativePursuit) +
                game::layout::PursuitLastKnownLocation,
            static_cast<const std::uint8_t*>(target) +
                game::layout::PursuitTargetPosition,
            sizeof(Vector3));
    }
    return true;
}

bool IPursuitView::RestoreActiveChaseFromPlayerSight() const {
    if (!IsValid() || GetPursuitStatus() != PursuitStatus::Cooldown ||
        !GameMemory::IsReadable(
            m_pNativePursuit,
            game::layout::PursuitState + sizeof(int))) {
        return false;
    }

    // These are the three pursuit-interface writes made by the supported
    // build's native active transition at 0x444C47..0x444C59. Keeping the
    // transaction together is
    // important: SoundAI reads PursuitState, while the HUD consumes the two
    // cooldown presentation fields.
    game::Field<float>(
        m_pNativePursuit,
        game::layout::PursuitMeterModeTimer) = 0.0f;
    game::Field<std::uint8_t>(
        m_pNativePursuit,
        game::layout::PursuitCooldownMeterDisplayed) = 0u;
    game::Field<int>(
        m_pNativePursuit,
        game::layout::PursuitState) =
            static_cast<int>(PursuitStatus::InitialChase);
    return true;
}

bool IPursuitView::ReadRuntimeState(
    PursuitRuntimeState& state) const {
    if (!IsValid() ||
        !GameMemory::IsReadable(
            m_pNativePursuit,
            game::layout::PursuitEnterSafehouseOnDone + 1u)) {
        return false;
    }

    state = {};
    state.status = GetPursuitStatus();
    state.target = GetTarget().GetNativeObject();
    state.targetSimable = GetTargetSimable();
    state.currentLevel = game::Field<int>(
        m_pNativePursuit, game::layout::PursuitCurrentLevel);
    state.copCount = GetNumCops();
    state.fullyEngagedCopCount = game::Field<int>(
        m_pNativePursuit,
        game::layout::PursuitFullyEngagedCopCount);
    state.helicopterSpawnCount = game::Field<int>(
        m_pNativePursuit,
        game::layout::PursuitHelicopterSpawns);
    state.baseHeat = game::Field<float>(
        m_pNativePursuit, game::layout::PursuitBaseHeat);
    state.maximumHeat = game::Field<float>(
        m_pNativePursuit, game::layout::PursuitMaximumHeat);
    state.heatScale = game::Field<float>(
        m_pNativePursuit, game::layout::PursuitHeatScale);
    state.pursuitDuration = GetPursuitDuration();
    state.evadeLevel = GetEvadeLevel();
    state.cooldownRemaining = GetCoolDownTimeRemaining();
    state.cooldownRequired = GetCoolDownTimeRequired();
    state.pursuitMeter = game::Field<float>(
        m_pNativePursuit, game::layout::PursuitMeter);
    state.bustedTimer = game::Field<float>(
        m_pNativePursuit, game::layout::PursuitBustedTimer);
    state.bustedIncrement = game::Field<float>(
        m_pNativePursuit, game::layout::PursuitBustedIncrement);
    state.backupCountdown = GetTimeToBackupSpawned();
    state.minimumDistanceToTarget = game::Field<float>(
        m_pNativePursuit,
        game::layout::PursuitMinimumDistanceToTarget);
    state.hiddenZoneTime = game::Field<float>(
        m_pNativePursuit, game::layout::PursuitHiddenZoneTime);
    state.timeSinceAnyCopSawPerp = game::Field<float>(
        m_pNativePursuit,
        game::layout::PursuitTimeSinceAnyCopSawPerp);
    std::memcpy(
        state.lastKnownLocation,
        static_cast<const std::uint8_t*>(m_pNativePursuit) +
            game::layout::PursuitLastKnownLocation,
        sizeof(state.lastKnownLocation));
    state.perpInSight = IsPerpInSight();
    state.perpBusted = IsPerpBusted();
    state.bailed = game::Field<std::uint8_t>(
        m_pNativePursuit, game::layout::PursuitIsBailed) != 0;
    state.collapseActive = game::Field<std::uint8_t>(
        m_pNativePursuit,
        game::layout::PursuitCollapseActive) != 0;
    state.enterSafehouseOnDone = game::Field<std::uint8_t>(
        m_pNativePursuit,
        game::layout::PursuitEnterSafehouseOnDone) != 0;
    return true;
}

}  // namespace cpa::nfs
