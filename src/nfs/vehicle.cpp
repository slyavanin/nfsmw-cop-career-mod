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

CSimable::CSimable(void* pNativeSimable)
    : m_pNativeSimable(pNativeSimable)
{
}

bool CSimable::IsValid() const
{
    return GameMemory::IsReadable(
        m_pNativeSimable, sizeof(void*) * 2);
}

void* CSimable::GetNativeObject() const
{
    return IsValid() ? m_pNativeSimable : nullptr;
}

CIVehicle CSimable::GetVehicle() const
{
    return CIVehicle(
        VehicleFacade::Find(
            GetNativeObject()));
}

bool CSimable::SetRacerBustedGoal(
    void* pPursuitAI) const
{
    return VehicleFacade::SetRacerBustedGoal(
        GetNativeObject(), pPursuitAI);
}

CAIVehicle::CAIVehicle(void* pNativeAI)
    : m_pNativeAI(pNativeAI)
{
}

bool CAIVehicle::IsValid() const
{
    return GameMemory::IsReadable(m_pNativeAI);
}

void* CAIVehicle::GetNativeObject() const
{
    return IsValid() ? m_pNativeAI : nullptr;
}

bool CAIVehicle::IsPoliceUnit() const
{
    return VehicleFacade::IsPoliceAi(
        GetNativeObject());
}

CAIPursuit CAIVehicle::GetPursuit() const
{
    return CAIPursuit(
        VehicleFacade::AiPursuit(
            GetNativeObject()));
}

CAITarget CAIVehicle::GetPersonalTarget() const
{
    return CAITarget(
        VehicleFacade::AiPersonalTarget(
            GetNativeObject()));
}

CIVehicle CAIVehicle::GetVehicle() const
{
    return CIVehicle(
        VehicleFacade::AiVehicle(
            GetNativeObject()));
}

CIVehicle::CIVehicle(void* pNativeVehicle)
    : m_pNativeVehicle(pNativeVehicle)
{
}

CIVehicle CIVehicle::Find(
    const CSimable& simable)
{
    return simable.GetVehicle();
}

bool CIVehicle::IsValid() const
{
    return GameMemory::IsReadable(m_pNativeVehicle);
}

void* CIVehicle::GetNativeObject() const
{
    return IsValid() ? m_pNativeVehicle : nullptr;
}

CSimable CIVehicle::GetSimable() const
{
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function =
        GameMemory::VirtualFunction<Function>(
            m_pNativeVehicle, 1);
    return CSimable(
        function ? function(m_pNativeVehicle) : nullptr);
}

const Vector3* CIVehicle::GetPosition() const
{
    return VehicleFacade::Position(
        GetNativeObject());
}

float CIVehicle::GetAbsoluteSpeed() const
{
    return VehicleFacade::AbsoluteSpeed(
        GetNativeObject());
}

bool CIVehicle::GetHeading(
    Vector3& heading) const
{
    return VehicleFacade::Heading(
        GetNativeObject(), &heading);
}

const char* CIVehicle::GetName() const
{
    return VehicleFacade::Name(
        GetNativeObject());
}

bool CIVehicle::IsPoliceVehicle() const
{
    return VehicleFacade::IsPoliceName(
        GetName());
}

bool CIVehicle::IsDestroyed() const
{
    return VehicleFacade::IsDestroyed(
        GetNativeObject());
}

bool CIVehicle::IsActive() const
{
    return VehicleFacade::IsActive(
        GetNativeObject());
}

CAIVehicle CIVehicle::GetAI() const
{
    return CAIVehicle(
        VehicleFacade::Ai(
            GetNativeObject()));
}

void* CIVehicle::FindInterface(
    std::uintptr_t nHandleFunction) const
{
    return VehicleFacade::FindInterface(
        GetNativeObject(), nHandleFunction);
}

bool CIVehicle::SetGlare(
    std::uint32_t nLight,
    bool bEnabled) const
{
    return VehicleFacade::SetGlare(
        GetNativeObject(), nLight, bEnabled);
}

void CIVehicle::SetPoliceLights(
    bool bEnabled) const
{
    VehicleFacade::SetPoliceLights(
        GetNativeObject(), bEnabled);
}

bool CIVehicle::CommitRacerBust() const
{
    return VehicleFacade::CommitRacerBust(
        GetNativeObject());
}

void* VehicleFacade::Find(void* simable) {
    if (!GameMemory::IsReadable(simable, 8)) return nullptr;
    void* comObject = *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(simable) + sizeof(void*));
    if (!GameMemory::IsReadable(comObject)) return nullptr;
    const auto getHandle = reinterpret_cast<GetInterfaceHandleFn>(
        GameMemory::Rebase(game::address::function::GetVehicleInterfaceHandle));
    const auto findInterface = reinterpret_cast<FindInterfaceFn>(
        GameMemory::Rebase(game::address::function::FindInterface));
    return findInterface(comObject, getHandle());
}

void* VehicleFacade::FindInterface(
    void* vehicle, std::uintptr_t handleFunction) {
    if (!GameMemory::IsReadable(vehicle)) return nullptr;
    using GetSimableFn = void*(CPA_THISCALL*)(void*);
    const auto getSimable =
        GameMemory::VirtualFunction<GetSimableFn>(vehicle, 1);
    void* simable = getSimable ? getSimable(vehicle) : nullptr;
    if (!GameMemory::IsReadable(simable, 8)) return nullptr;
    void* comObject = *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(simable) + sizeof(void*));
    if (!GameMemory::IsReadable(comObject)) return nullptr;
    const auto getHandle = reinterpret_cast<GetInterfaceHandleFn>(
        GameMemory::Rebase(handleFunction));
    const auto findInterface = reinterpret_cast<FindInterfaceFn>(
        GameMemory::Rebase(game::address::function::FindInterface));
    return getHandle && findInterface
        ? findInterface(comObject, getHandle())
        : nullptr;
}

const Vector3* VehicleFacade::Position(void* vehicle) {
    using Function = const Vector3*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(vehicle, 3);
    return function ? function(vehicle) : nullptr;
}

float VehicleFacade::AbsoluteSpeed(void* vehicle) {
    using Function = float(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        vehicle, game::slot::VehicleAbsoluteSpeed);
    return function &&
           GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))
        ? std::fabs(function(vehicle))
        : 0.0f;
}

bool VehicleFacade::Heading(void* vehicle, Vector3* heading) {
    if (!heading) return false;
    using Function = void(CPA_THISCALL*)(void*, Vector3*);
    const auto function = GameMemory::VirtualFunction<Function>(
        vehicle, game::slot::VehicleComputeHeading);
    if (!function ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function))) {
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

bool VehicleFacade::SetGlare(
    void* vehicle, std::uint32_t light, bool enabled) {
    using Function =
        void(CPA_THISCALL*)(void*, std::uint32_t);
    const auto function = GameMemory::VirtualFunction<Function>(
        vehicle,
        enabled
            ? game::slot::VehicleGlareOn
            : game::slot::VehicleGlareOff);
    if (!function ||
        !GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(function))) {
        return false;
    }
    function(vehicle, light);
    return true;
}

void VehicleFacade::SetPoliceLights(void* vehicle, bool enabled) {
    // These are VehicleFX::LightID bits used by the stock renderer for the
    // red, blue and centre police-light channels. Rework Extras consumes the
    // same native glare state, so no renderer-specific ownership is needed.
    constexpr std::uint32_t kPoliceLightChannels[] = {
        0x1000u,
        0x2000u,
        0x4000u,
    };
    for (const auto channel : kPoliceLightChannels) {
        SetGlare(vehicle, channel, enabled);
    }
}

const char* VehicleFacade::Name(void* vehicle) {
    using Function = const char*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(vehicle, 19);
    return function ? function(vehicle) : nullptr;
}

bool VehicleFacade::IsDestroyed(void* vehicle) {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(vehicle, 31);
    return !function || function(vehicle);
}

bool VehicleFacade::IsActive(void* vehicle) {
    using Function = bool(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(vehicle, 34);
    return function && function(vehicle);
}

void* VehicleFacade::Ai(void* vehicle) {
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        vehicle, game::slot::VehicleAi);
    return function ? function(vehicle) : nullptr;
}

void* VehicleFacade::AiPursuit(void* ai) {
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        ai, game::slot::VehiclePursuit);
    return function ? function(ai) : nullptr;
}

void* VehicleFacade::AiPersonalTarget(void* ai) {
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        ai, game::slot::LegacyGetTarget);
    return function ? function(ai) : nullptr;
}

void* VehicleFacade::AiVehicle(void* ai) {
    using Function = void*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(
        ai, game::slot::AiVehicle);
    return function ? function(ai) : nullptr;
}

bool VehicleFacade::IsPoliceAi(void* ai) {
    if (!GameMemory::IsReadable(ai)) return false;
    const void* table = *reinterpret_cast<void**>(ai);
    return table == reinterpret_cast<void*>(
                        GameMemory::Rebase(
                            game::address::vtable::
                                AiCopCarVehicleInterface)) ||
           table == reinterpret_cast<void*>(
                        GameMemory::Rebase(game::address::vtable::AiHelicopter));
}

bool VehicleFacade::IsPoliceName(const char* szVehicleName) {
    if (!szVehicleName) return false;
    for (; szVehicleName[0] &&
           szVehicleName[1] &&
           szVehicleName[2];
         ++szVehicleName) {
        const char a =
            static_cast<char>(szVehicleName[0] & ~0x20);
        const char b =
            static_cast<char>(szVehicleName[1] & ~0x20);
        const char c =
            static_cast<char>(szVehicleName[2] & ~0x20);
        if (a == 'C' && b == 'O' && c == 'P') {
            return true;
        }
    }
    return false;
}

bool VehicleFacade::SetRacerBustedGoal(void* simable, void* pursuitAi) {
    if (!GameMemory::IsReadable(simable) || !GameMemory::IsReadable(pursuitAi)) {
        return false;
    }

    using SetAiFlagsFn =
        void(CPA_THISCALL*)(void*, std::uint32_t);
    using SetGoalFn =
        void(CPA_THISCALL*)(void*, const std::uint32_t*);
    using CommitGoalFn = void(CPA_THISCALL*)(void*);
    using BuildStringHashFn =
        std::uint32_t(CPA_CDECL*)(const char*);

    const auto setAiFlags = GameMemory::VirtualFunction<SetAiFlagsFn>(
        simable, game::slot::SimableSetAiFlags);
    const auto setGoal = GameMemory::VirtualFunction<SetGoalFn>(
        pursuitAi,
        game::slot::PursuitAiSetInPositionGoal);
    const auto commitGoal = GameMemory::VirtualFunction<CommitGoalFn>(
        pursuitAi, game::slot::PursuitAiCommitGoal);
    if (!setAiFlags || !setGoal || !commitGoal ||
        !GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(setAiFlags)) ||
        !GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(setGoal)) ||
        !GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(commitGoal))) {
        return false;
    }

    const auto buildStringHash =
        reinterpret_cast<BuildStringHashFn>(
            GameMemory::Rebase(game::address::function::BuildStringHash));
    if (!GameMemory::IsExecutableAddress(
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

bool VehicleFacade::CommitRacerBust(void* vehicle) {
    void* bustState = FindInterface(
        vehicle,
        game::address::function::
            GetRacerBustStateInterfaceHandle);
    if (!GameMemory::IsReadable(
            bustState,
            game::layout::RacerBustStateProgress +
                sizeof(float)) ||
        *reinterpret_cast<void**>(bustState) !=
            reinterpret_cast<void*>(
                GameMemory::Rebase(
                    game::address::vtable::
                        RacerBustStateInterface))) {
        return false;
    }

    using ReadyFn = bool(CPA_THISCALL*)(void*);
    using CommitFn = void(CPA_THISCALL*)(void*);
    const auto ready = GameMemory::VirtualFunction<ReadyFn>(
        bustState, game::slot::RacerBustStateReady);
    const auto commit = GameMemory::VirtualFunction<CommitFn>(
        bustState, game::slot::RacerBustStateCommit);
    if (!ready || !commit ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(ready)) ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(commit))) {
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
