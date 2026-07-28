#include "nfs/pursuit.hpp"

#include <cstdint>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs {

void* PursuitFacade::Target(void* pursuit) {
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        pursuit, game::slot::PursuitTarget);
    return function ? function(pursuit) : nullptr;
}

int PursuitFacade::CopCount(void* pursuit) {
    using Function = int(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        pursuit, game::slot::PursuitCopCount);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(pursuit)
        : 0;
}

int PursuitFacade::HudUnitCount(void* pursuit) {
    using Function = int(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        pursuit, game::slot::PursuitHudUnitCount);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(pursuit)
        : 0;
}

float PursuitFacade::CooldownSecondsRemaining(void* pursuit) {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        pursuit, game::slot::PursuitCooldownSecondsRemaining);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(pursuit)
        : 0.0f;
}

bool PursuitFacade::IsSupported(void* pursuit) {
    return GameMemory::IsReadable(pursuit) &&
        *reinterpret_cast<void**>(pursuit) ==
            reinterpret_cast<void*>(
                GameMemory::Rebase(game::address::vtable::PursuitInterface));
}

bool PursuitFacade::PerpInSight(void* pursuit) {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        pursuit, game::slot::PursuitPerpInSight);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)) &&
           function(pursuit);
}

float PursuitFacade::ArrestProgress(void* pursuit) {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        pursuit, game::slot::PursuitArrestProgress);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(pursuit)
        : 0.0f;
}

bool PursuitFacade::MeterCanShowBusted(void* pursuit) {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        pursuit, game::slot::PursuitCanShowBusted);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)) &&
           function(pursuit);
}

bool PursuitFacade::IsPerpBusted(void* pursuit) {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        pursuit, game::slot::PursuitIsPerpBusted);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)) &&
           function(pursuit);
}

PursuitStatus PursuitFacade::Status(void* pursuit) {
    using Function = int(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        pursuit, game::slot::PursuitStatus);
    if (!function ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))) {
        return PursuitStatus::Unknown;
    }
    const int value = function(pursuit);
    return value >= static_cast<int>(PursuitStatus::InitialChase) &&
                   value <= static_cast<int>(PursuitStatus::Evaded)
        ? static_cast<PursuitStatus>(value)
        : PursuitStatus::Unknown;
}

bool PursuitFacade::InCooldown(void* pursuit) {
    return Status(pursuit) ==
        PursuitStatus::Cooldown;
}

PursuitChaseLockUpdate
PursuitFacade::KeepRaceTargetActive(
    void* pursuit) {
    PursuitChaseLockUpdate update{};
    if (!IsSupported(pursuit) ||
        !GameMemory::IsReadable(
            pursuit,
            game::layout::PursuitStateTimer +
                sizeof(float)) ||
        IsPerpBusted(pursuit)) {
        return update;
    }

    void* target = Target(pursuit);
    if (!target ||
        !TargetSimable(target)) {
        return update;
    }

    update.applied = true;
    update.previousStatus = Status(pursuit);

    auto& inSight = game::Field<std::uint8_t>(
        pursuit,
        game::layout::PursuitPerpInSight);
    update.sightRestored = inSight == 0;
    inSight = 1u;

    game::Field<std::uint8_t>(
        pursuit,
        game::layout::PursuitIsBailed) = 0u;

    if (GameMemory::IsReadable(
            target,
            game::layout::PursuitTargetActive +
                sizeof(std::uint8_t))) {
        auto& active = game::Field<std::uint8_t>(
            target,
            game::layout::PursuitTargetActive);
        update.targetReactivated = active == 0;
        active = 1u;
    }

    if (update.previousStatus ==
            PursuitStatus::Cooldown ||
        update.previousStatus ==
            PursuitStatus::Evaded) {
        game::Field<int>(
            pursuit,
            game::layout::PursuitState) =
                static_cast<int>(
                    PursuitStatus::InitialChase);
        game::Field<float>(
            pursuit,
            game::layout::
                PursuitCooldownSecondsRemaining) =
                    0.0f;
        game::Field<float>(
            pursuit,
            game::layout::PursuitStateTimer) =
                0.0f;
        update.stateRestored = true;
    }
    return update;
}

void* PursuitFacade::TargetSimable(void* target) {
    if (!GameMemory::IsReadable(
            target,
            game::layout::PursuitTargetSimable + sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(target) +
        game::layout::PursuitTargetSimable);
}

bool PursuitFacade::TargetActive(void* target) {
    return GameMemory::IsReadable(
               target,
               game::layout::PursuitTargetActive +
                   sizeof(std::uint8_t)) &&
        game::Field<std::uint8_t>(
            target, game::layout::PursuitTargetActive) != 0;
}

bool PursuitFacade::RemoveVehicle(void* pursuit, void* vehicle) {
    using Function = bool(CPA_THISCALL*)(void*, void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        pursuit, game::slot::PursuitRemoveVehicle);
    return function && vehicle && function(pursuit, vehicle);
}

void PursuitFacade::AcquireTarget(void* target, void* simable) {
    if (!target || !simable || TargetSimable(target) == simable) {
        return;
    }
    using Function = void(CPA_THISCALL*)(void*, void*);
    const auto function = reinterpret_cast<Function>(
        GameMemory::Rebase(game::address::function::AcquirePursuitTarget));
    function(target, simable);
}

void PursuitFacade::ClearTarget(void* target) {
    if (!target) return;
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        GameMemory::Rebase(game::address::function::ClearPursuitTarget));
    function(target);
}

}  // namespace cpa::nfs
