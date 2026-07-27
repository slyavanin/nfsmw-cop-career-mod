#include "nfs/pursuit.hpp"

#include <cstdint>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs {

void* PursuitTarget(void* pursuit) {
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(
        pursuit, game::slot::PursuitTarget);
    return function ? function(pursuit) : nullptr;
}

int PursuitCopCount(void* pursuit) {
    using Function = int(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(
        pursuit, game::slot::PursuitCopCount);
    return function &&
           IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(pursuit)
        : 0;
}

int PursuitHudUnitCount(void* pursuit) {
    using Function = int(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(
        pursuit, game::slot::PursuitHudUnitCount);
    return function &&
           IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(pursuit)
        : 0;
}

float PursuitEvadeLevel(void* pursuit) {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(pursuit, 7);
    return function &&
           IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(pursuit)
        : 0.0f;
}

bool IsSupportedPursuit(void* pursuit) {
    return IsReadable(pursuit) &&
        *reinterpret_cast<void**>(pursuit) ==
            reinterpret_cast<void*>(
                Rebase(game::address::vtable::PursuitInterface));
}

bool PursuitPerpInSight(void* pursuit) {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(
        pursuit, game::slot::PursuitPerpInSight);
    return function &&
           IsExecutableAddress(reinterpret_cast<void*>(function)) &&
           function(pursuit);
}

float PursuitTimeUntilBusted(void* pursuit) {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(pursuit, 24);
    return function &&
           IsExecutableAddress(reinterpret_cast<void*>(function))
        ? function(pursuit)
        : 0.0f;
}

bool PursuitMeterCanShowBusted(void* pursuit) {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(
        pursuit, game::slot::PursuitCanShowBusted);
    return function &&
           IsExecutableAddress(reinterpret_cast<void*>(function)) &&
           function(pursuit);
}

bool PursuitIsPerpBusted(void* pursuit) {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(
        pursuit, game::slot::PursuitIsPerpBusted);
    return function &&
           IsExecutableAddress(reinterpret_cast<void*>(function)) &&
           function(pursuit);
}

PursuitStatus GetPursuitStatus(void* pursuit) {
    using Function = int(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(
        pursuit, game::slot::PursuitStatus);
    if (!function ||
        !IsExecutableAddress(reinterpret_cast<void*>(function))) {
        return PursuitStatus::Unknown;
    }
    const int value = function(pursuit);
    return value >= static_cast<int>(PursuitStatus::InitialChase) &&
                   value <= static_cast<int>(PursuitStatus::Evaded)
        ? static_cast<PursuitStatus>(value)
        : PursuitStatus::Unknown;
}

bool PursuitInCooldown(void* pursuit) {
    return GetPursuitStatus(pursuit) ==
        PursuitStatus::Cooldown;
}

void* TargetSimable(void* target) {
    if (!IsReadable(
            target,
            game::layout::PursuitTargetSimable + sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(target) +
        game::layout::PursuitTargetSimable);
}

bool TargetActive(void* target) {
    return IsReadable(
               target,
               game::layout::PursuitTargetActive +
                   sizeof(std::uint8_t)) &&
        game::Field<std::uint8_t>(
            target, game::layout::PursuitTargetActive) != 0;
}

bool RemovePursuitVehicle(void* pursuit, void* vehicle) {
    using Function = bool(CPA_THISCALL*)(void*, void*);
    const auto function = VirtualFunction<Function>(
        pursuit, game::slot::PursuitRemoveVehicle);
    return function && vehicle && function(pursuit, vehicle);
}

void AcquireTarget(void* target, void* simable) {
    if (!target || !simable || TargetSimable(target) == simable) {
        return;
    }
    using Function = void(CPA_THISCALL*)(void*, void*);
    const auto function = reinterpret_cast<Function>(
        Rebase(game::address::function::AcquirePursuitTarget));
    function(target, simable);
}

void ClearTarget(void* target) {
    if (!target) return;
    using Function = void(CPA_THISCALL*)(void*);
    const auto function = reinterpret_cast<Function>(
        Rebase(game::address::function::ClearPursuitTarget));
    function(target);
}

}  // namespace cpa::nfs
