#include "nfs/pursuit.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs {

CAITarget::CAITarget(void* pNativeTarget)
    : m_pNativeTarget(pNativeTarget)
{
}

bool CAITarget::IsValid() const {
    return GameMemory::IsReadable(
        m_pNativeTarget,
        game::layout::PursuitTargetActive +
            sizeof(std::uint8_t));
}

void* CAITarget::GetNativeObject() const {
    return IsValid() ? m_pNativeTarget : nullptr;
}

void* CAITarget::GetSimable() const {
    if (!GameMemory::IsReadable(
            m_pNativeTarget,
            game::layout::PursuitTargetSimable + sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(m_pNativeTarget) +
        game::layout::PursuitTargetSimable);
}

bool CAITarget::IsActive() const {
    return IsValid() &&
        game::Field<std::uint8_t>(
            m_pNativeTarget,
            game::layout::PursuitTargetActive) != 0;
}

void CAITarget::Acquire(void* pSimable) const {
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

void CAITarget::Clear() const {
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

CAIPursuit::CAIPursuit(void* pNativePursuit)
    : m_pNativePursuit(pNativePursuit)
{
}

bool CAIPursuit::IsValid() const {
    return GameMemory::IsReadable(m_pNativePursuit) &&
        *reinterpret_cast<void**>(m_pNativePursuit) ==
            reinterpret_cast<void*>(
                GameMemory::Rebase(
                    game::address::vtable::PursuitInterface));
}

bool CAIPursuit::SetHeatRange(float minimum, float maximum) const {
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

void* CAIPursuit::GetNativeObject() const {
    return IsValid() ? m_pNativePursuit : nullptr;
}

void* CAIPursuit::GetMethodAddress(PursuitMethod method) const {
    const auto slot = static_cast<std::size_t>(method);
    if (!IsValid() ||
        slot >= static_cast<std::size_t>(PursuitMethod::Count)) {
        return nullptr;
    }
    const auto function = GameMemory::VirtualFunction<void*>(
        m_pNativePursuit, slot);
    return GameMemory::IsExecutableAddress(function)
        ? function
        : nullptr;
}

CAITarget CAIPursuit::GetTarget() const {
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitTarget);
    return CAITarget(function
        ? function(m_pNativePursuit)
        : nullptr);
}

void* CAIPursuit::GetTargetSimable() const {
    return GetTarget().GetSimable();
}

int CAIPursuit::GetCopCount() const {
    using Function = int(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitCopCount);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(m_pNativePursuit)
        : 0;
}

int CAIPursuit::GetHudUnitCount() const {
    using Function = int(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitHudUnitCount);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(m_pNativePursuit)
        : 0;
}

float CAIPursuit::GetElapsedSeconds() const {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit,
        game::slot::PursuitElapsedSeconds);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(m_pNativePursuit)
        : 0.0f;
}

float CAIPursuit::GetEvadeLevel() const {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(PursuitMethod::GetEvadeLevel));
    return function ? function(m_pNativePursuit) : 0.0f;
}

float CAIPursuit::GetCooldownSecondsRemaining() const {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit,
        game::slot::PursuitCooldownSecondsRemaining);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(m_pNativePursuit)
        : 0.0f;
}

float CAIPursuit::GetCooldownSecondsRequired() const {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(
            PursuitMethod::GetCoolDownTimeRequired));
    return function ? function(m_pNativePursuit) : 0.0f;
}

float CAIPursuit::GetBackupCountdownSeconds() const {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(
            PursuitMethod::GetTimeToBackupSpawned));
    return function ? function(m_pNativePursuit) : 0.0f;
}

bool CAIPursuit::IsPerpInSight() const {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitPerpInSight);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)) &&
           function(m_pNativePursuit);
}

float CAIPursuit::GetArrestProgress() const {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitArrestProgress);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(m_pNativePursuit)
        : 0.0f;
}

bool CAIPursuit::CanShowBustedMeter() const {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitCanShowBusted);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)) &&
           function(m_pNativePursuit);
}

bool CAIPursuit::IsPerpBusted() const {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitIsPerpBusted);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)) &&
           function(m_pNativePursuit);
}

PursuitStatus CAIPursuit::GetStatus() const {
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

bool CAIPursuit::IsInCooldown() const {
    return GetStatus() ==
        PursuitStatus::Cooldown;
}

bool CAIPursuit::ShouldEnd() const {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(PursuitMethod::ShouldEnd));
    return function && function(m_pNativePursuit);
}

bool CAIPursuit::AddVehicle(void* pVehicle) const {
    using Function = bool(CPA_THISCALL*)(void*, void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(PursuitMethod::AddVehicle));
    return function && pVehicle &&
        function(m_pNativePursuit, pVehicle);
}

bool CAIPursuit::RemoveVehicle(void* pVehicle) const {
    using Function = bool(CPA_THISCALL*)(void*, void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitRemoveVehicle);
    return function && pVehicle &&
        function(m_pNativePursuit, pVehicle);
}

bool CAIPursuit::AddRoadBlock(void* pRoadBlock) const {
    using Function = void(CPA_THISCALL*)(void*, void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(PursuitMethod::AddRoadBlock));
    if (!function || !pRoadBlock) return false;
    function(m_pNativePursuit, pRoadBlock);
    return true;
}

int CAIPursuit::RequestRoadBlock() const {
    using Function = int(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(PursuitMethod::RequestRoadBlock));
    return function ? function(m_pNativePursuit) : 0;
}

void* CAIPursuit::RequestGroundSupport() const {
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(PursuitMethod::RequestGroundSupport));
    return function ? function(m_pNativePursuit) : nullptr;
}

void CAIPursuit::ClearGroundSupportRequest() const {
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(
            PursuitMethod::ClearGroundSupportRequest));
    if (function) function(m_pNativePursuit);
}

void CAIPursuit::EndCurrentFormation() const {
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(PursuitMethod::EndCurrentFormation));
    if (function) function(m_pNativePursuit);
}

void CAIPursuit::BailPursuit() const {
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(PursuitMethod::BailPursuit));
    if (function) function(m_pNativePursuit);
}

void CAIPursuit::EndPursuitEnteringSafehouse() const {
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(
            PursuitMethod::EndPursuitEnteringSafehouse));
    if (function) function(m_pNativePursuit);
}

void CAIPursuit::LockInPursuitAttributes() const {
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(PursuitMethod::LockInPursuitAttribs));
    if (function) function(m_pNativePursuit);
}

void CAIPursuit::SetBustedTimerToZero() const {
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GetMethodAddress(PursuitMethod::SetBustedTimerToZero));
    if (function) function(m_pNativePursuit);
}

bool CAIPursuit::ReportPerpSighted() const {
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
                3u * sizeof(float))) {
        std::memcpy(
            static_cast<std::uint8_t*>(m_pNativePursuit) +
                game::layout::PursuitLastKnownLocation,
            static_cast<const std::uint8_t*>(target) +
                game::layout::PursuitTargetPosition,
            3u * sizeof(float));
    }
    return true;
}

bool CAIPursuit::RestoreActiveChaseFromPlayerSight() const {
    if (!IsValid() || GetStatus() != PursuitStatus::Cooldown ||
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

bool CAIPursuit::ReadRuntimeState(
    PursuitRuntimeState& state) const {
    if (!IsValid() ||
        !GameMemory::IsReadable(
            m_pNativePursuit,
            game::layout::PursuitEnterSafehouseOnDone + 1u)) {
        return false;
    }

    state = {};
    state.status = GetStatus();
    state.target = GetTarget().GetNativeObject();
    state.targetSimable = GetTargetSimable();
    state.currentLevel = game::Field<int>(
        m_pNativePursuit, game::layout::PursuitCurrentLevel);
    state.copCount = GetCopCount();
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
    state.pursuitDuration = GetElapsedSeconds();
    state.evadeLevel = GetEvadeLevel();
    state.cooldownRemaining = GetCooldownSecondsRemaining();
    state.cooldownRequired = GetCooldownSecondsRequired();
    state.pursuitMeter = game::Field<float>(
        m_pNativePursuit, game::layout::PursuitMeter);
    state.bustedTimer = game::Field<float>(
        m_pNativePursuit, game::layout::PursuitBustedTimer);
    state.bustedIncrement = game::Field<float>(
        m_pNativePursuit, game::layout::PursuitBustedIncrement);
    state.backupCountdown = GetBackupCountdownSeconds();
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

void* PursuitFacade::Target(void* pursuit) {
    return CAIPursuit(pursuit).GetTarget().
        GetNativeObject();
}

int PursuitFacade::CopCount(void* pursuit) {
    return CAIPursuit(pursuit).GetCopCount();
}

int PursuitFacade::HudUnitCount(void* pursuit) {
    return CAIPursuit(pursuit).GetHudUnitCount();
}

float PursuitFacade::ElapsedSeconds(void* pursuit) {
    return CAIPursuit(pursuit).GetElapsedSeconds();
}

float PursuitFacade::CooldownSecondsRemaining(void* pursuit) {
    return CAIPursuit(pursuit).
        GetCooldownSecondsRemaining();
}

bool PursuitFacade::IsSupported(void* pursuit) {
    return CAIPursuit(pursuit).IsValid();
}

bool PursuitFacade::PerpInSight(void* pursuit) {
    return CAIPursuit(pursuit).IsPerpInSight();
}

float PursuitFacade::ArrestProgress(void* pursuit) {
    return CAIPursuit(pursuit).GetArrestProgress();
}

bool PursuitFacade::MeterCanShowBusted(void* pursuit) {
    return CAIPursuit(pursuit).CanShowBustedMeter();
}

bool PursuitFacade::IsPerpBusted(void* pursuit) {
    return CAIPursuit(pursuit).IsPerpBusted();
}

PursuitStatus PursuitFacade::Status(void* pursuit) {
    return CAIPursuit(pursuit).GetStatus();
}

bool PursuitFacade::InCooldown(void* pursuit) {
    return CAIPursuit(pursuit).IsInCooldown();
}

void* PursuitFacade::TargetSimable(void* target) {
    return CAITarget(target).GetSimable();
}

bool PursuitFacade::TargetActive(void* target) {
    return CAITarget(target).IsActive();
}

bool PursuitFacade::RemoveVehicle(
    void* pursuit, void* vehicle) {
    return CAIPursuit(pursuit).RemoveVehicle(vehicle);
}

void PursuitFacade::AcquireTarget(void* target, void* simable) {
    CAITarget(target).Acquire(simable);
}

void PursuitFacade::ClearTarget(void* target) {
    CAITarget(target).Clear();
}

}  // namespace cpa::nfs
