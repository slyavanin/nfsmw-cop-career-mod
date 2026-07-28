#include "nfs/pursuit.hpp"

#include <cstdint>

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

void* CAIPursuit::GetNativeObject() const {
    return IsValid() ? m_pNativePursuit : nullptr;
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

PursuitChaseLockUpdate
CAIPursuit::KeepRaceTargetActive() const {
    PursuitChaseLockUpdate update{};
    if (!IsValid() ||
        !GameMemory::IsReadable(
            m_pNativePursuit,
            game::layout::PursuitStateTimer +
                sizeof(float)) ||
        IsPerpBusted()) {
        return update;
    }

    const CAITarget target = GetTarget();
    if (!target.IsValid() ||
        !target.GetSimable()) {
        return update;
    }

    update.applied = true;
    update.previousStatus = GetStatus();

    auto& inSight = game::Field<std::uint8_t>(
        m_pNativePursuit,
        game::layout::PursuitPerpInSight);
    update.sightRestored = inSight == 0;
    inSight = 1u;

    game::Field<std::uint8_t>(
        m_pNativePursuit,
        game::layout::PursuitIsBailed) = 0u;

    if (GameMemory::IsReadable(
            target.GetNativeObject(),
            game::layout::PursuitTargetActive +
                sizeof(std::uint8_t))) {
        auto& active = game::Field<std::uint8_t>(
            target.GetNativeObject(),
            game::layout::PursuitTargetActive);
        update.targetReactivated = active == 0;
        active = 1u;
    }

    if (update.previousStatus ==
            PursuitStatus::Cooldown ||
        update.previousStatus ==
            PursuitStatus::Evaded) {
        game::Field<int>(
            m_pNativePursuit,
            game::layout::PursuitState) =
                static_cast<int>(
                    PursuitStatus::InitialChase);
        game::Field<float>(
            m_pNativePursuit,
            game::layout::
                PursuitCooldownSecondsRemaining) =
                    0.0f;
        game::Field<float>(
            m_pNativePursuit,
            game::layout::PursuitStateTimer) =
                0.0f;
        update.stateRestored = true;
    }
    return update;
}

bool CAIPursuit::RemoveVehicle(void* pVehicle) const {
    using Function = bool(CPA_THISCALL*)(void*, void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        m_pNativePursuit, game::slot::PursuitRemoveVehicle);
    return function && pVehicle &&
        function(m_pNativePursuit, pVehicle);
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

PursuitChaseLockUpdate
PursuitFacade::KeepRaceTargetActive(void* pursuit) {
    return CAIPursuit(pursuit).KeepRaceTargetActive();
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
