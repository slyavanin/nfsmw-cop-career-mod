#include "nfs/collision_filters.hpp"
#include "physics/physics_system.hpp"
#include "nfs/mw05/constants.hpp"
#include "core/x86.hpp"
#include "core/constants/platform_constants.hpp"

#include <cmath>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/code_patch.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/executable_profile.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/language.hpp"

namespace cpa::nfs
{
namespace
{
constexpr std::size_t kCollisionHookPatchCount = 6;
}

namespace
{
// Local exe 325304a2...a968: 783C98h skips collision instances when their
// flags intersect the query mask. Live BARRIER_SPLINE_500/501/502/505/520/2021
// instances have C0h; traffic uses 40h, while PlayerCar and racers use zero.
constexpr std::uint32_t kBarrierExclusion = 0x40;

bool IsWritableObject(void* object, std::size_t size)
{
    MEMORY_BASIC_INFORMATION info{};
    if (!object || !VirtualQuery(object, &info, sizeof(info)) || info.State != MEM_COMMIT || (
            info.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
    {
        return false;
    }
    const auto protection = info.Protect & platform::PageProtectionMask;
    const auto start = reinterpret_cast<std::uintptr_t>(object);
    const auto end = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
    return (protection == PAGE_READWRITE || protection == PAGE_WRITECOPY || protection == PAGE_EXECUTE_READWRITE ||
            protection == PAGE_EXECUTE_WRITECOPY) && start <= end && size <= end - start;
}

bool PlayerCollisionObjects(void* player, void*& body, void*& collider)
{
    // ISimable::GetRigidBody returns the secondary IRigidBody at RigidBody+48h.
    if (!GameMemory::IsReadable(player, game::layout::SimableRigidBody + sizeof(void*)) || GameMemory::VirtualFunction<
            void*>(player, game::slot::SimableGetRigidBody) != reinterpret_cast<void*>(GameMemory::Rebase(
            game::address::function::SimableGetRigidBody
        )))
    {
        return false;
    }
    auto* rigid = game::Field<std::uint8_t*>(player, game::layout::SimableRigidBody);
    if (reinterpret_cast<std::uintptr_t>(rigid) < game::layout::RigidBodyInterface || GameMemory::VirtualFunction<void
            *>(rigid, game::slot::RigidBodyGetSimable) != reinterpret_cast<void*>(GameMemory::Rebase(
            game::address::function::RigidBodyGetSimable
        )))
    {
        return false;
    }
    body = rigid - game::layout::RigidBodyInterface;
    if (!IsWritableObject(body, game::layout::RigidBodyExclusionMask + sizeof(std::uint32_t)) || game::Field<void*>(
            body,
            game::layout::RigidBodySimable
        ) != player)
    {
        return false;
    }
    collider = game::Field<void*>(body, game::layout::RigidBodyWorldCollider);
    return IsWritableObject(collider, game::layout::WorldColliderSize);
}

void ClearCollisionCache(void* collider)
{
    // Native thiscall, no stack arguments. Releases cached lists and clears
    // WCollider+80h; the next native update rebuilds them using the new mask.
    using Function = void(CPA_THISCALL*)(void*);
    reinterpret_cast<Function>(GameMemory::Rebase(game::address::function::ClearWorldColliderCache))(collider);
}

using CorrectCameraFn = bool(CPA_THISCALL*)(void*, void*, void*);
using QueryWorldFn = int(CPA_THISCALL*)(void*, void*, void*, int);
bool (*CameraBarrierEnabled)() = nullptr;

bool CPA_FASTCALL CorrectCamera(void* camera, void*, void* position, void* target)
{
    const auto original = reinterpret_cast<CorrectCameraFn>(GameMemory::Rebase(
        game::address::function::CorrectCameraCollision
    ));
    void* collider = nullptr;
    if (CameraBarrierEnabled && CameraBarrierEnabled() && GameMemory::IsReadable(
            camera,
            game::layout::CameraWorldCollider + sizeof(void*)
        ))
    {
        collider = game::Field<void*>(camera, game::layout::CameraWorldCollider);
        if (!IsWritableObject(collider, game::layout::WorldColliderSize))
        {
            collider = nullptr;
        }
    }
    if (!collider)
    {
        return original(camera, position, target);
    }
    auto& mask = game::Field<std::uint32_t>(collider, game::layout::WorldColliderExclusionMask);
    const auto savedBit = mask & kBarrierExclusion;
    if (!savedBit)
    {
        mask |= kBarrierExclusion;
        ClearCollisionCache(collider);
    }
    // 470FE0h updates the camera's WCollider, then uses its cached candidates
    // for obstruction and ground checks. Both must see the same exclusion.
    const bool result = original(camera, position, target);
    if (!savedBit)
    {
        mask &= ~kBarrierExclusion;
        ClearCollisionCache(collider);
    }
    return result;
}

int CPA_FASTCALL CameraWorldQuery(void* query, void*, void* segment, void* result, int flags)
{
    const auto original = reinterpret_cast<QueryWorldFn>(GameMemory::Rebase(
        game::address::function::QueryWorldCollision
    ));
    if (!CameraBarrierEnabled || !CameraBarrierEnabled())
    {
        return original(query, segment, result, flags);
    }
    // Camera helpers construct a separate {exclusionMask, flags} query on the
    // stack. Preserve the native function's changes to the second field.
    auto& mask = *static_cast<std::uint32_t*>(query);
    const auto savedBit = mask & kBarrierExclusion;
    mask |= kBarrierExclusion;
    const int hit = original(query, segment, result, flags);
    mask = (mask & ~kBarrierExclusion) | savedBit;
    return hit;
}
} // namespace

bool CPhysicsSystem::HasDirectViewOf(const IVehicleView& observer, const IVehicleView& target) const
{
    const auto* from = observer.GetPosition();
    const auto* to = target.GetPosition();
    return from && to && HasDirectViewBetween(*from, *to);
}

bool CPhysicsSystem::HasDirectViewBetween(const Vector3& origin, const Vector3& destination) const
{
    const auto* from = &origin;
    const auto* to = &destination;
    if (!GameMemory::MatchesCode(
            game::address::function::QueryWorldCollision,
            profile::kExpectedQueryWorldCollision
        ))
    {
        return false;
    }

    // QueryWorldCollision takes two padded physics-space endpoints, an
    // 8-byte query and a 58h-byte hit record. IVehicle::GetPosition already
    // uses physics coordinates (Y up). The conversion at camera callsite
    // 470E93h is only for camera-space input and must not be repeated here.
    // Raise the segment to driver height instead of tracing along the road.
    alignas(game::layout::NativeVectorAlignment) float segment[game::world_collision::SegmentFloatCount] = {
        from->x,
        from->y + game::world_collision::DriverHeightMeters,
        from->z,
        0.0f,
        to->x,
        to->y + game::world_collision::DriverHeightMeters,
        to->z,
        0.0f
    };
    for (float coordinate : segment)
    {
        if (!std::isfinite(coordinate))
        {
            return false;
        }
    }
    std::uint32_t query[game::world_collision::QueryWordCount] = {0, game::world_collision::VisibilityMask};
    alignas(game::layout::NativeVectorAlignment) std::uint8_t result[game::layout::WorldCollisionResultSize] = {};
    const auto queryWorld = reinterpret_cast<QueryWorldFn>(GameMemory::Rebase(
        game::address::function::QueryWorldCollision
    ));
    return queryWorld(query, segment, result, game::world_collision::VisibilityQueryMode) == 0;
}

bool CPlayerBarrierFilter::IsSupported()
{
    using namespace game::address::function;
    return GameMemory::MatchesCode(SimableGetRigidBody, profile::kExpectedSimableGetRigidBody) &&
           GameMemory::MatchesCode(RigidBodyGetSimable, profile::kExpectedRigidBodyGetSimable) &&
           GameMemory::MatchesCode(InitializeRigidBodyExclusionMask, profile::kExpectedInitializeRigidBodyExclusionMask)
           && GameMemory::MatchesCode(
               InitializeWorldColliderExclusionMask,
               profile::kExpectedInitializeWorldColliderExclusionMask
           ) && GameMemory::MatchesCode(FilterWorldCollisionInstance, profile::kExpectedFilterWorldCollisionInstance) &&
           GameMemory::MatchesCode(ClearWorldColliderCache, profile::kExpectedClearWorldColliderCache);
}

bool CPlayerBarrierFilter::Apply(const ISimableView& currentPlayer)
{
    if (!IsSupported())
    {
        return false;
    }
    void* player = currentPlayer.GetNativeObject();
    void* body = nullptr;
    void* collider = nullptr;
    if (!PlayerCollisionObjects(player, body, collider))
    {
        return false;
    }
    if (m_player != player || m_body != body || m_collider != collider)
    {
        Restore(currentPlayer);
        m_player = player;
        m_body = body;
        m_collider = collider;
        m_bodyBit = game::Field<std::uint32_t>(body, game::layout::RigidBodyExclusionMask) & kBarrierExclusion;
        m_colliderBit = game::Field<std::uint32_t>(collider, game::layout::WorldColliderExclusionMask) &
                        kBarrierExclusion;
    }
    auto& bodyMask = game::Field<std::uint32_t>(body, game::layout::RigidBodyExclusionMask);
    auto& colliderMask = game::Field<std::uint32_t>(collider, game::layout::WorldColliderExclusionMask);
    if (!(bodyMask & kBarrierExclusion) || !(colliderMask & kBarrierExclusion))
    {
        bodyMask |= kBarrierExclusion;
        colliderMask |= kBarrierExclusion;
        ClearCollisionCache(collider);
    }
    return true;
}

void CPlayerBarrierFilter::Restore(const ISimableView& currentPlayer)
{
    void* player = currentPlayer.GetNativeObject();
    void* body = nullptr;
    void* collider = nullptr;
    // Reacquire through the live player: the old world may already be destroyed.
    if (m_player && m_player == player && IsSupported() && PlayerCollisionObjects(player, body, collider) && m_body ==
        body)
    {
        auto& mask = game::Field<std::uint32_t>(body, game::layout::RigidBodyExclusionMask);
        mask = (mask & ~kBarrierExclusion) | m_bodyBit;
        if (m_collider == collider)
        {
            auto& worldMask = game::Field<std::uint32_t>(collider, game::layout::WorldColliderExclusionMask);
            worldMask = (worldMask & ~kBarrierExclusion) | m_colliderBit;
            ClearCollisionCache(collider);
        }
    }
    m_player = m_body = m_collider = nullptr;
    m_bodyBit = m_colliderBit = 0;
}

bool CPlayerBarrierFilter::IsAppliedTo(const ISimableView& currentPlayer) const
{
    void* player = currentPlayer.GetNativeObject();
    void* body = nullptr;
    void* collider = nullptr;
    return m_player && m_player == player && PlayerCollisionObjects(player, body, collider) && m_body == body &&
           m_collider == collider && (game::Field<std::uint32_t>(body, game::layout::RigidBodyExclusionMask) &
                                      kBarrierExclusion) && (game::Field<std::uint32_t>(
                                                                 collider,
                                                                 game::layout::WorldColliderExclusionMask
                                                             ) & kBarrierExclusion);
}

bool CCameraBarrierFilter::Install(bool (*enabled)())
{
    static bool installed = false;
    if (installed)
    {
        return true;
    }
    if (!enabled || !CPlayerBarrierFilter::IsSupported() || !GameMemory::MatchesCode(
            game::address::function::CorrectCameraCollision,
            profile::kExpectedCorrectCameraCollision
        ) || !GameMemory::MatchesCode(
            game::address::function::QueryWorldCollision,
            profile::kExpectedQueryWorldCollision
        ) || !GameMemory::MatchesCode(
            game::address::function::CameraColliderAccess,
            profile::kExpectedCameraColliderAccess
        ))
    {
        return false;
    }

    struct CallPatch
    {
        std::uintptr_t address;
        std::uint8_t expected[x86::RelativeBranchSize];
        std::uint8_t replacement[x86::RelativeBranchSize];
    } patches[kCollisionHookPatchCount]{};
    std::size_t count = 0;
    const auto prepare = [&](std::uintptr_t address, std::uintptr_t original, const void* hook)
    {
        auto& patch = patches[count++];
        patch.address = address;
        auto* call = reinterpret_cast<std::uint8_t*>(GameMemory::Rebase(address));
        patch.expected[0] = patch.replacement[0] = x86::CallRelative;
        const auto oldOffset = static_cast<std::int32_t>(original - (address + x86::RelativeBranchSize));
        const auto newOffset = reinterpret_cast<std::intptr_t>(hook) - reinterpret_cast<std::intptr_t>(
                                   call + x86::RelativeBranchSize);
        std::memcpy(patch.expected + 1, &oldOffset, sizeof(oldOffset));
        std::memcpy(patch.replacement + 1, &newOffset, sizeof(newOffset));
        return GameMemory::IsExecutableAddress(call) && GameMemory::IsReadable(call, x86::RelativeBranchSize) &&
               std::memcmp(call, patch.expected, x86::RelativeBranchSize) == 0;
    };
    for (auto address : game::address::callsite::CorrectCameraCollision)
    {
        if (!prepare(
            address,
            game::address::function::CorrectCameraCollision,
            reinterpret_cast<const void*>(&CorrectCamera)
        ))
        {
            return false;
        }
    }
    for (auto address : game::address::callsite::CameraWorldCollision)
    {
        if (!prepare(
            address,
            game::address::function::QueryWorldCollision,
            reinterpret_cast<const void*>(&CameraWorldQuery)
        ))
        {
            return false;
        }
    }

    for (std::size_t i = 0; i < count; ++i)
    {
        const auto& patch = patches[i];
        if (!CodePatcher::Patch(patch.address, patch.expected, patch.replacement, x86::RelativeBranchSize, false))
        {
            while (i > 0)
            {
                const auto& previous = patches[--i];
                CodePatcher::Patch(
                    previous.address,
                    previous.expected,
                    previous.replacement,
                    x86::RelativeBranchSize,
                    true
                );
            }
            // Any adapter left after a failed rollback remains a native passthrough.
            return false;
        }
    }
    CameraBarrierEnabled = enabled;
    installed = true;
    return true;
}
} // namespace cpa::nfs
