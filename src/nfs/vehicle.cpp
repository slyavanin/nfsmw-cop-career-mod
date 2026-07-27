#include "nfs/vehicle.hpp"

#include <cmath>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs {
namespace {

using GetInterfaceHandleFn = void*(CPA_CDECL*)();
using FindInterfaceFn = void*(CPA_THISCALL*)(void*, void*);

}  // namespace

void* FindIVehicle(void* simable) {
    if (!IsReadable(simable, 8)) return nullptr;
    void* comObject = *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(simable) + sizeof(void*));
    if (!IsReadable(comObject)) return nullptr;
    const auto getHandle = reinterpret_cast<GetInterfaceHandleFn>(
        Rebase(game::address::global::VehicleInterfaceHandle));
    const auto findInterface = reinterpret_cast<FindInterfaceFn>(
        Rebase(game::address::function::FindInterface));
    return findInterface(comObject, getHandle());
}

void* FindVehicleInterface(
    void* vehicle, std::uintptr_t handleFunction) {
    if (!IsReadable(vehicle)) return nullptr;
    using GetSimableFn = void*(CPA_THISCALL*)(void*);
    const auto getSimable =
        VirtualFunction<GetSimableFn>(vehicle, 1);
    void* simable = getSimable ? getSimable(vehicle) : nullptr;
    if (!IsReadable(simable, 8)) return nullptr;
    void* comObject = *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(simable) + sizeof(void*));
    if (!IsReadable(comObject)) return nullptr;
    const auto getHandle = reinterpret_cast<GetInterfaceHandleFn>(
        Rebase(handleFunction));
    const auto findInterface = reinterpret_cast<FindInterfaceFn>(
        Rebase(game::address::function::FindInterface));
    return getHandle && findInterface
        ? findInterface(comObject, getHandle())
        : nullptr;
}

const Vector3* VehiclePosition(void* vehicle) {
    using Function = const Vector3*(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(vehicle, 3);
    return function ? function(vehicle) : nullptr;
}

float VehicleAbsoluteSpeed(void* vehicle) {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(
        vehicle, game::slot::VehicleAbsoluteSpeed);
    return function &&
           IsExecutableAddress(reinterpret_cast<void*>(function))
        ? std::fabs(function(vehicle))
        : 0.0f;
}

bool VehicleHeading(void* vehicle, Vector3* heading) {
    if (!heading) return false;
    using Function = void(CPA_THISCALL*)(void*, Vector3*);
    const auto function = VirtualFunction<Function>(
        vehicle, game::slot::VehicleComputeHeading);
    if (!function ||
        !IsExecutableAddress(reinterpret_cast<void*>(function))) {
        return false;
    }

    *heading = Vector3{};
    function(vehicle, heading);
    const float horizontalLengthSquared =
        heading->x * heading->x + heading->z * heading->z;
    if (horizontalLengthSquared < 0.0001f) return false;
    const float inverseLength =
        1.0f / std::sqrt(horizontalLengthSquared);
    heading->x *= inverseLength;
    heading->y = 0.0f;
    heading->z *= inverseLength;
    return true;
}

bool SetVehicleGlare(
    void* vehicle, std::uint32_t light, bool enabled) {
    using Function =
        void(CPA_THISCALL*)(void*, std::uint32_t);
    const auto function = VirtualFunction<Function>(
        vehicle,
        enabled
            ? game::slot::VehicleGlareOn
            : game::slot::VehicleGlareOff);
    if (!function ||
        !IsExecutableAddress(
            reinterpret_cast<void*>(function))) {
        return false;
    }
    function(vehicle, light);
    return true;
}

void SetVehiclePoliceLights(void* vehicle, bool enabled) {
    // These are VehicleFX::LightID bits used by the stock renderer for the
    // red, blue and centre police-light channels. Rework Extras consumes the
    // same native glare state, so no renderer-specific ownership is needed.
    constexpr std::uint32_t kPoliceLightChannels[] = {
        0x1000u,
        0x2000u,
        0x4000u,
    };
    for (const auto channel : kPoliceLightChannels) {
        SetVehicleGlare(vehicle, channel, enabled);
    }
}

const char* VehicleName(void* vehicle) {
    using Function = const char*(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(vehicle, 19);
    return function ? function(vehicle) : nullptr;
}

bool VehicleDestroyed(void* vehicle) {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(vehicle, 31);
    return !function || function(vehicle);
}

bool VehicleActive(void* vehicle) {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(vehicle, 34);
    return function && function(vehicle);
}

void* VehicleAI(void* vehicle) {
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(
        vehicle, game::slot::VehicleAi);
    return function ? function(vehicle) : nullptr;
}

void* VehiclePursuit(void* ai) {
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(
        ai, game::slot::VehiclePursuit);
    return function ? function(ai) : nullptr;
}

void* AiPersonalTarget(void* ai) {
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(
        ai, game::slot::LegacyGetTarget);
    return function ? function(ai) : nullptr;
}

void* AiVehicleObject(void* ai) {
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = VirtualFunction<Function>(
        ai, game::slot::AiVehicle);
    return function ? function(ai) : nullptr;
}

bool IsPoliceAi(void* ai) {
    if (!IsReadable(ai)) return false;
    const void* table = *reinterpret_cast<void**>(ai);
    return table == reinterpret_cast<void*>(
                        Rebase(
                            game::address::vtable::
                                AiCopCarVehicleInterface)) ||
           table == reinterpret_cast<void*>(
                        Rebase(game::address::vtable::AiHelicopter));
}

bool SetAiRacerBustedGoal(void* simable, void* pursuitAi) {
    if (!IsReadable(simable) || !IsReadable(pursuitAi)) {
        return false;
    }

    using SetAiFlagsFn =
        void(CPA_THISCALL*)(void*, std::uint32_t);
    using SetGoalFn =
        void(CPA_THISCALL*)(void*, const std::uint32_t*);
    using CommitGoalFn = void(CPA_THISCALL*)(void*);
    using BuildStringHashFn =
        std::uint32_t(CPA_CDECL*)(const char*);

    const auto setAiFlags = VirtualFunction<SetAiFlagsFn>(
        simable, game::slot::SimableSetAiFlags);
    const auto setGoal = VirtualFunction<SetGoalFn>(
        pursuitAi,
        game::slot::PursuitAiSetInPositionGoal);
    const auto commitGoal = VirtualFunction<CommitGoalFn>(
        pursuitAi, game::slot::PursuitAiCommitGoal);
    if (!setAiFlags || !setGoal || !commitGoal ||
        !IsExecutableAddress(
            reinterpret_cast<void*>(setAiFlags)) ||
        !IsExecutableAddress(
            reinterpret_cast<void*>(setGoal)) ||
        !IsExecutableAddress(
            reinterpret_cast<void*>(commitGoal))) {
        return false;
    }

    const auto buildStringHash =
        reinterpret_cast<BuildStringHashFn>(
            Rebase(game::address::function::BuildStringHash));
    if (!IsExecutableAddress(
            reinterpret_cast<void*>(buildStringHash))) {
        return false;
    }

    // This mirrors speed.exe:0x44463B..0x44466F. It transfers control of the
    // caught vehicle to AIActionStopShort instead of touching its physics or
    // the local player's input state.
    setAiFlags(simable, 0x7000u);
    const std::uint32_t stopGoal =
        buildStringHash("AIGoalStopShort");
    setGoal(pursuitAi, &stopGoal);
    commitGoal(pursuitAi);
    return true;
}

bool CommitAiRacerBust(void* vehicle) {
    void* bustState = FindVehicleInterface(
        vehicle,
        game::address::function::
            GetRacerBustStateInterfaceHandle);
    if (!IsReadable(
            bustState,
            game::layout::RacerBustStateProgress +
                sizeof(float)) ||
        *reinterpret_cast<void**>(bustState) !=
            reinterpret_cast<void*>(
                Rebase(
                    game::address::vtable::
                        RacerBustStateInterface))) {
        return false;
    }

    using ReadyFn = bool(CPA_THISCALL*)(void*);
    using CommitFn = void(CPA_THISCALL*)(void*);
    const auto ready = VirtualFunction<ReadyFn>(
        bustState, game::slot::RacerBustStateReady);
    const auto commit = VirtualFunction<CommitFn>(
        bustState, game::slot::RacerBustStateCommit);
    if (!ready || !commit ||
        !IsExecutableAddress(reinterpret_cast<void*>(ready)) ||
        !IsExecutableAddress(reinterpret_cast<void*>(commit))) {
        return false;
    }

    // ReworkExtras calls Ready() and then Commit(). Native AIPursuit marks
    // its own offender as busted, but in police-player mode it does not feed
    // this separate racer-controller progress value. Synchronize only after
    // AIPursuit has already confirmed Busted, then use the exact native
    // commit method instead of freezing physics or player controls.
    float& progress = game::Field<float>(
        bustState, game::layout::RacerBustStateProgress);
    if (!std::isfinite(progress) || progress < 1.0f) {
        progress = 1.0f;
    }
    if (!ready(bustState)) return false;
    commit(bustState);
    return true;
}

}  // namespace cpa::nfs
