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

}  // namespace cpa::nfs
