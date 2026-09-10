#include "nfs/vehicle.hpp"

#include <cmath>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "nfs/executable_profile.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs {
namespace {

using GetInterfaceHandleFn = void*(CPA_CDECL*)();
using FindInterfaceFn = void*(CPA_THISCALL*)(void*, void*);

// Local exe 325304a2...a968: 783C98h skips collision instances when their
// flags intersect the query mask. Live BARRIER_SPLINE_500/501/502/505/520/2021
// instances have C0h; traffic uses 40h, while PlayerCar and racers use zero.
constexpr std::uint32_t kBarrierExclusion = 0x40;

template <std::size_t N>
bool MatchesCode(std::uintptr_t address, const std::uint8_t (&bytes)[N]) {
    const auto* code = reinterpret_cast<const void*>(GameMemory::Rebase(address));
    return GameMemory::IsExecutableAddress(code) &&
        GameMemory::IsReadable(code, N) && std::memcmp(code, bytes, N) == 0;
}

bool IsWritableObject(void* object, std::size_t size) {
    MEMORY_BASIC_INFORMATION info{};
    if (!object || !VirtualQuery(object, &info, sizeof(info)) ||
        info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
        return false;
    const auto protection = info.Protect & 0xFF;
    const auto start = reinterpret_cast<std::uintptr_t>(object);
    const auto end = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
    return (protection == PAGE_READWRITE || protection == PAGE_WRITECOPY ||
            protection == PAGE_EXECUTE_READWRITE || protection == PAGE_EXECUTE_WRITECOPY) &&
        start <= end && size <= end - start;
}

bool PlayerCollisionObjects(void* player, void*& body, void*& collider) {
    // ISimable::GetRigidBody returns the secondary IRigidBody at RigidBody+48h.
    if (!GameMemory::IsReadable(player, game::layout::SimableRigidBody + sizeof(void*)) ||
        GameMemory::VirtualFunction<void*>(player, game::slot::SimableGetRigidBody) !=
            reinterpret_cast<void*>(GameMemory::Rebase(game::address::function::SimableGetRigidBody))) return false;
    auto* rigid = game::Field<std::uint8_t*>(player, game::layout::SimableRigidBody);
    if (reinterpret_cast<std::uintptr_t>(rigid) < game::layout::RigidBodyInterface ||
        GameMemory::VirtualFunction<void*>(rigid, game::slot::RigidBodyGetSimable) !=
            reinterpret_cast<void*>(GameMemory::Rebase(game::address::function::RigidBodyGetSimable))) return false;
    body = rigid - game::layout::RigidBodyInterface;
    if (!IsWritableObject(body, game::layout::RigidBodyExclusionMask + sizeof(std::uint32_t)) ||
        game::Field<void*>(body, game::layout::RigidBodySimable) != player) return false;
    collider = game::Field<void*>(body, game::layout::RigidBodyWorldCollider);
    return IsWritableObject(collider, game::layout::WorldColliderSize);
}

void ClearCollisionCache(void* collider) {
    // Native thiscall, no stack arguments. Releases cached lists and clears
    // WCollider+80h; the next native update rebuilds them using the new mask.
    using Function = void(CPA_THISCALL*)(void*);
    reinterpret_cast<Function>(GameMemory::Rebase(
        game::address::function::ClearWorldColliderCache))(collider);
}

using CorrectCameraFn = bool(CPA_THISCALL*)(void*, void*, void*);
using QueryWorldFn = int(CPA_THISCALL*)(void*, void*, void*, int);
bool (*CameraBarrierEnabled)() = nullptr;

bool CPA_FASTCALL CorrectCamera(void* camera, void*, void* position, void* target) {
    const auto original = reinterpret_cast<CorrectCameraFn>(GameMemory::Rebase(
        game::address::function::CorrectCameraCollision));
    void* collider = nullptr;
    if (CameraBarrierEnabled && CameraBarrierEnabled() &&
        GameMemory::IsReadable(camera, game::layout::CameraWorldCollider + sizeof(void*))) {
        collider = game::Field<void*>(camera, game::layout::CameraWorldCollider);
        if (!IsWritableObject(collider, game::layout::WorldColliderSize)) collider = nullptr;
    }
    if (!collider) return original(camera, position, target);
    auto& mask = game::Field<std::uint32_t>(collider, game::layout::WorldColliderExclusionMask);
    const auto savedBit = mask & kBarrierExclusion;
    if (!savedBit) {
        mask |= kBarrierExclusion;
        ClearCollisionCache(collider);
    }
    // 470FE0h updates the camera's WCollider, then uses its cached candidates
    // for obstruction and ground checks. Both must see the same exclusion.
    const bool result = original(camera, position, target);
    if (!savedBit) {
        mask &= ~kBarrierExclusion;
        ClearCollisionCache(collider);
    }
    return result;
}

int CPA_FASTCALL CameraWorldQuery(void* query, void*, void* segment, void* result, int flags) {
    const auto original = reinterpret_cast<QueryWorldFn>(GameMemory::Rebase(
        game::address::function::QueryWorldCollision));
    if (!CameraBarrierEnabled || !CameraBarrierEnabled())
        return original(query, segment, result, flags);
    // Camera helpers construct a separate {exclusionMask, flags} query on the
    // stack. Preserve the native function's changes to the second field.
    auto& mask = *static_cast<std::uint32_t*>(query);
    const auto savedBit = mask & kBarrierExclusion;
    mask |= kBarrierExclusion;
    const int hit = original(query, segment, result, flags);
    mask = (mask & ~kBarrierExclusion) | savedBit;
    return hit;
}

}  // namespace

bool CIVehicle::HasDirectViewOf(const CIVehicle& target) const {
    const auto* from = GetPosition();
    const auto* to = target.GetPosition();
    if (!from || !to ||
        !MatchesCode(game::address::function::QueryWorldCollision,
            profile::kExpectedQueryWorldCollision)) return false;

    // QueryWorldCollision takes two padded physics-space endpoints, an
    // 8-byte query and a 58h-byte hit record. IVehicle::GetPosition already
    // uses physics coordinates (Y up). The conversion at camera callsite
    // 470E93h is only for camera-space input and must not be repeated here.
    // Raise the segment to driver height instead of tracing along the road.
    alignas(16) float segment[8] = {
        from->x, from->y + 1.0f, from->z, 0.0f,
        to->x, to->y + 1.0f, to->z, 0.0f};
    for (float coordinate : segment) {
        if (!std::isfinite(coordinate)) return false;
    }
    std::uint32_t query[2] = {0, 3};
    alignas(16) std::uint8_t result[0x58] = {};
    const auto queryWorld = reinterpret_cast<QueryWorldFn>(GameMemory::Rebase(
        game::address::function::QueryWorldCollision));
    return queryWorld(query, segment, result, 2) == 0;
}

bool CPlayerBarrierFilter::IsSupported() {
    using namespace game::address::function;
    return MatchesCode(SimableGetRigidBody, profile::kExpectedSimableGetRigidBody) &&
        MatchesCode(RigidBodyGetSimable, profile::kExpectedRigidBodyGetSimable) &&
        MatchesCode(InitializeRigidBodyExclusionMask,
            profile::kExpectedInitializeRigidBodyExclusionMask) &&
        MatchesCode(InitializeWorldColliderExclusionMask,
            profile::kExpectedInitializeWorldColliderExclusionMask) &&
        MatchesCode(FilterWorldCollisionInstance, profile::kExpectedFilterWorldCollisionInstance) &&
        MatchesCode(game::address::function::ClearWorldColliderCache,
            profile::kExpectedClearWorldColliderCache);
}

bool CPlayerBarrierFilter::Apply(const CSimable& currentPlayer) {
    if (!IsSupported()) return false;
    void* player = currentPlayer.GetNativeObject();
    void* body = nullptr;
    void* collider = nullptr;
    if (!PlayerCollisionObjects(player, body, collider)) return false;
    if (m_player != player || m_body != body || m_collider != collider) {
        Restore(currentPlayer);
        m_player = player;
        m_body = body;
        m_collider = collider;
        m_bodyBit = game::Field<std::uint32_t>(body, game::layout::RigidBodyExclusionMask) & kBarrierExclusion;
        m_colliderBit = game::Field<std::uint32_t>(collider, game::layout::WorldColliderExclusionMask) & kBarrierExclusion;
    }
    auto& bodyMask = game::Field<std::uint32_t>(body, game::layout::RigidBodyExclusionMask);
    auto& colliderMask = game::Field<std::uint32_t>(collider, game::layout::WorldColliderExclusionMask);
    if (!(bodyMask & kBarrierExclusion) || !(colliderMask & kBarrierExclusion)) {
        bodyMask |= kBarrierExclusion;
        colliderMask |= kBarrierExclusion;
        ClearCollisionCache(collider);
    }
    return true;
}

void CPlayerBarrierFilter::Restore(const CSimable& currentPlayer) {
    void* player = currentPlayer.GetNativeObject();
    void* body = nullptr;
    void* collider = nullptr;
    // Reacquire through the live player: the old world may already be destroyed.
    if (m_player && m_player == player && IsSupported() &&
        PlayerCollisionObjects(player, body, collider) && m_body == body) {
        auto& mask = game::Field<std::uint32_t>(body, game::layout::RigidBodyExclusionMask);
        mask = (mask & ~kBarrierExclusion) | m_bodyBit;
        if (m_collider == collider) {
            auto& worldMask = game::Field<std::uint32_t>(collider, game::layout::WorldColliderExclusionMask);
            worldMask = (worldMask & ~kBarrierExclusion) | m_colliderBit;
            ClearCollisionCache(collider);
        }
    }
    m_player = m_body = m_collider = nullptr;
    m_bodyBit = m_colliderBit = 0;
}

bool CPlayerBarrierFilter::IsAppliedTo(const CSimable& currentPlayer) const {
    void* player = currentPlayer.GetNativeObject();
    void* body = nullptr;
    void* collider = nullptr;
    return m_player && m_player == player &&
        PlayerCollisionObjects(player, body, collider) &&
        m_body == body && m_collider == collider &&
        (game::Field<std::uint32_t>(body, game::layout::RigidBodyExclusionMask) & kBarrierExclusion) &&
        (game::Field<std::uint32_t>(collider, game::layout::WorldColliderExclusionMask) & kBarrierExclusion);
}

bool CCameraBarrierFilter::Install(bool (*enabled)()) {
    static bool installed = false;
    if (installed) return true;
    if (!enabled || !CPlayerBarrierFilter::IsSupported() ||
        !MatchesCode(game::address::function::CorrectCameraCollision,
            profile::kExpectedCorrectCameraCollision) ||
        !MatchesCode(game::address::function::QueryWorldCollision,
            profile::kExpectedQueryWorldCollision) ||
        !MatchesCode(game::address::function::CameraColliderAccess,
            profile::kExpectedCameraColliderAccess)) return false;

    struct CallPatch {
        std::uintptr_t address;
        std::uint8_t expected[5];
        std::uint8_t replacement[5];
    } patches[6]{};
    std::size_t count = 0;
    const auto prepare = [&](std::uintptr_t address, std::uintptr_t original, const void* hook) {
        auto& patch = patches[count++];
        patch.address = address;
        auto* call = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(address));
        patch.expected[0] = patch.replacement[0] = 0xE8;
        const auto oldOffset = static_cast<std::int32_t>(original - (address + 5));
        const auto newOffset = static_cast<std::int32_t>(
            reinterpret_cast<std::intptr_t>(hook) - reinterpret_cast<std::intptr_t>(call + 5));
        std::memcpy(patch.expected + 1, &oldOffset, sizeof(oldOffset));
        std::memcpy(patch.replacement + 1, &newOffset, sizeof(newOffset));
        return GameMemory::IsExecutableAddress(call) && GameMemory::IsReadable(call, 5) &&
            std::memcmp(call, patch.expected, 5) == 0;
    };
    for (auto address : game::address::callsite::CorrectCameraCollision)
        if (!prepare(address, game::address::function::CorrectCameraCollision,
                reinterpret_cast<const void*>(&CorrectCamera))) return false;
    for (auto address : game::address::callsite::CameraWorldCollision)
        if (!prepare(address, game::address::function::QueryWorldCollision,
                reinterpret_cast<const void*>(&CameraWorldQuery))) return false;

    for (std::size_t i = 0; i < count; ++i) {
        const auto& patch = patches[i];
        if (!CodePatcher::Patch(patch.address, patch.expected, patch.replacement, 5, false)) {
            while (i > 0) {
                const auto& previous = patches[--i];
                CodePatcher::Patch(previous.address, previous.expected, previous.replacement, 5, true);
            }
            // Any adapter left after a failed rollback remains a native passthrough.
            return false;
        }
    }
    CameraBarrierEnabled = enabled;
    installed = true;
    return true;
}

CSimable::CSimable(void* pNativeSimable)
    : m_pNativeSimable(pNativeSimable)
{
}

bool CSimable::RequestDespawn() const {
    using KillFn = void(CPA_THISCALL*)(void*);
    const auto kill = GameMemory::VirtualFunction<KillFn>(m_pNativeSimable, 2);
    const auto address = GameMemory::Rebase(game::address::function::SimableKill);
    static constexpr std::uint8_t signature[] = {
        0x51, 0x56, 0x8B, 0xF1, 0x57, 0x8D, 0x46, 0xD4};
    const auto* code = reinterpret_cast<const void*>(address);
    if (reinterpret_cast<std::uintptr_t>(kill) != address ||
        !GameMemory::IsExecutableAddress(code) ||
        !GameMemory::IsReadable(code, sizeof(signature)) ||
        std::memcmp(code, signature, sizeof(signature)) != 0 ||
        !GameMemory::IsReadable(m_pNativeSimable, 0x1D)) return false;
    // Native Kill marks Simable+0x1C, queues its owner with 0x676540,
    // and unregisters its activities. Destruction is left to the world manager.
    if (!game::Field<std::uint8_t>(m_pNativeSimable, 0x1C)) kill(m_pNativeSimable);
    return true;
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

bool CIVehicle::SetPoliceLightChannels(
    std::uint32_t nChannels,
    bool bEnabled) const
{
    return VehicleFacade::SetPoliceLightChannels(
        GetNativeObject(), nChannels, bEnabled);
}

void CIVehicle::SetPoliceLights(
    bool bEnabled) const
{
    VehicleFacade::SetPoliceLights(
        GetNativeObject(), bEnabled);
}

bool CIVehicle::ForceStopOn() const
{
    return VehicleFacade::ForceStopOn(
        GetNativeObject());
}

bool CIVehicle::ForceStopOn(
    std::uint32_t nStopType) const
{
    return VehicleFacade::ForceStopOn(
        GetNativeObject(), nStopType);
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
    // Returning from the career menu can leave the previous light owner in
    // IVehicle base destruction (vtable 0x890970). Its glare slots point to
    // _purecall even though both the object and function memory are readable.
    const auto address = reinterpret_cast<std::uintptr_t>(function);
    if (!function ||
        address == GameMemory::Rebase(game::address::function::PureCall) ||
        !GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(function))) {
        return false;
    }
    function(vehicle, light);
    return true;
}

void VehicleFacade::SetPoliceLights(void* vehicle, bool enabled) {
    SetPoliceLightChannels(
        vehicle, game::vehicle_light::PoliceAll, enabled);
}

bool VehicleFacade::SetPoliceLightChannels(
    void* vehicle, std::uint32_t channels, bool enabled) {
    channels &= game::vehicle_light::PoliceAll;
    if (channels == 0u) return true;

    // Stock cop paths submit the combined mask in one virtual call. This is
    // significant for renderers that observe the glare transition atomically.
    return SetGlare(vehicle, channels, enabled);
}

const char* VehicleFacade::Name(void* vehicle) {
    using Function = const char*(CPA_THISCALL*)(void*);
    const auto function = GameMemory::VirtualFunction<Function>(vehicle, 19);
    return function ? function(vehicle) : nullptr;
}

const char* VehicleFacade::DisplayName(void* vehicle) {
    const char* name = Name(vehicle);
    if (!name || !*name) return nullptr;

    // Labels.bin uses manufacturer/model keys, not IVehicle's type name.
    // Keep the displayed text in the language resource (also used by car mods).
    static constexpr struct { const char* type; const char* key; } names[] = {
        {"DB9", "ASTONMARTIN_DB9"}, {"A3", "AUDI_A3_20T"},
        {"A4", "AUDI_A4_32"}, {"TT", "AUDI_TT"},
        {"BMWM3", "BMW_M3_CSL"}, {"BMWM3GTR", "BMW_M3_GTR"},
        {"BMWM3GTRE46", "BMW_M3_GTRE46"}, {"CTS", "CADILLAC_CTS"},
        {"CAMARO", "CHEVROLET_CAMARO"}, {"COBALTSS", "CHEVROLET_COBALTSS"},
        {"CORVETTE", "CORVETTE_CORVETTE_CAR"},
        {"CORVETTEC6R", "CORVETTE_CORVETTEC6R"}, {"VIPER", "DODGE_VIPER"},
        {"PUNTO", "FIAT_PUNTO"}, {"FORDGT", "FORD_FORDGT"},
        {"MUSTANGGT", "FORD_MUSTANGGT"}, {"GALLARDO", "LAMBORGHINI_GALLARDO"},
        {"MURCIELAGO", "LAMBORGHINI_MURCIELAGO"}, {"IS300", "LEXUS_IS300"},
        {"ELISE", "LOTUS_ELISE"}, {"RX7", "MAZDA_RX7"}, {"RX8", "MAZDA_RX8"},
        {"RX8SPEEDT", "MAZDA_RX8SPEED"}, {"SLR", "MCLAREN_SLR"},
        {"CLK500", "MERCEDES_CLK500"}, {"SL500", "MERCEDES_SL500"},
        {"SL65", "MERCEDES_SL65"}, {"ECLIPSEGT", "MITSUBISHI_ECLIPSEGT"},
        {"LANCEREVO8", "MITSUBISHI_LANCEREVO8"}, {"GTO", "PONTIAC_GTO"},
        {"911GT2", "PORSCHE_911GT2"}, {"911TURBO", "PORSCHE_911TURBO"},
        {"997S", "PORSCHE_997S"}, {"CARRERAGT", "PORSCHE_CARRERA_GT"},
        {"CAYMANS", "PORSCHE_CAYMANS"}, {"CLIO", "RENAULT_CLIO"},
        {"IMPREZAWRX", "SUBARU_IMPREZZAWRX"}, {"SUPRA", "TOYOTA_SUPRA"},
        {"MONARO", "VAUXHALL_MONARO"}, {"GTI", "VOLKSWAGEN_GTI"},
    };
    char key[96]{};
    for (const auto& entry : names) {
        if (lstrcmpiA(name, entry.type) == 0) {
            lstrcpyA(key, "CARNAME_");
            lstrcatA(key, entry.key);
            break;
        }
    }
    if (!key[0]) {
        // Alternate key used by the stock frontend at 0x007A9454.
        lstrcpyA(key, "CAR_NAME_");
        lstrcpynA(key + 9, name, static_cast<int>(sizeof(key) - 9));
    }
    std::uint32_t hash = 0xFFFFFFFFu;
    for (const char* p = key; *p; ++p) {
        unsigned char c = static_cast<unsigned char>(*p);
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        hash = hash * 33u + c;
    }

    // Native optional lookup: hash in EDX, ECX unused, char* result in EAX.
    // 0x0056BC10 is a different wrapper that substitutes a missing-string key.
    const auto address = reinterpret_cast<const void*>(GameMemory::Rebase(0x0056BB80u));
    static constexpr unsigned char signature[] = {0x53, 0x8B, 0x1D, 0x80, 0xCF, 0x91, 0x00};
    const auto count = reinterpret_cast<const unsigned*>(GameMemory::Rebase(0x0091CF78u));
    if (!GameMemory::IsReadable(address, sizeof(signature)) ||
        !GameMemory::IsExecutableAddress(address) ||
        std::memcmp(address, signature, sizeof(signature)) != 0 ||
        !GameMemory::IsReadable(count, sizeof(*count)) || !*count) return name;
    using Lookup = const char*(CPA_FASTCALL*)(void*, std::uint32_t);
    const char* localized = reinterpret_cast<Lookup>(const_cast<void*>(address))(nullptr, hash);
    return GameMemory::IsReadable(localized, 1) && *localized ? localized : name;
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
    // A readable PlayerCar can already be in base-interface destruction:
    // live menu-exit crash: vtable=0x00890970, slot 43=0x007C5200 (_purecall).
    // Executability alone does not make that method callable. Report no AI so
    // pursuit synchronization stops before touching the outgoing native object.
    const auto address = reinterpret_cast<std::uintptr_t>(function);
    if (!function || address == GameMemory::Rebase(game::address::function::PureCall) ||
        !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(function))) {
        return nullptr;
    }
    return function(vehicle);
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

bool VehicleFacade::ForceStopOn(void* vehicle) {
    return ForceStopOn(
        vehicle, game::vehicle_stop::ForceStop);
}

bool VehicleFacade::ForceStopOn(
    void* vehicle,
    std::uint32_t stopType) {
    if (!GameMemory::IsReadable(vehicle)) return false;

    using Function =
        void(CPA_THISCALL*)(void*, std::uint32_t);
    const auto function = GameMemory::VirtualFunction<Function>(
        vehicle, game::slot::VehicleForceStopOn);
    if (!function ||
        !GameMemory::IsExecutableAddress(
            reinterpret_cast<void*>(function))) {
        return false;
    }

    // Stock AI-racer arrest reaches this slot through speed.exe:0x005E9240.
    // The caller chooses native ForceStopType flags. InputPlayer consumes
    // InstantStop; these flags alone do not immobilize an AI driving task.
    function(vehicle, stopType);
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
