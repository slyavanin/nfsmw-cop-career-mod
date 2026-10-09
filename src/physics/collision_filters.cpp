#include "physics/world_collision_query.hpp"
#include "camera/camera_collision.hpp"
#include "physics/collision_filters.hpp"
#include "physics/rigid_body.hpp"
#include "physics/physics_system.hpp"
#include "platform/mw05/constants.hpp"
#include "platform/x86.hpp"
#include "platform/platform_constants.hpp"

#include <cmath>
#include <cstring>

#include "platform/calling_conventions.hpp"
#include "platform/code_patch.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/executable_profile.hpp"
#include "platform/mw05/native.hpp"
#include "ui/language/language.hpp"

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

bool GetPlayerCollisionObjects(native::ISimable* player, native::RigidBody*& body, native::WCollider*& collider)
{
    const auto rigid = RigidBodyView::Find(static_cast<native::ISimable*>(player));
    body = rigid.GetNativeObject();
    const auto world = rigid.GetWorldCollider();
    collider = world.GetNativeObject();
    return body && world.IsWritable();
}

void ClearCollisionCache(native::WCollider* collider)
{
    WColliderView(collider).ClearCache();
}

bool (*CameraBarrierEnabled)() = nullptr;

bool CPA_FASTCALL CorrectCamera(
    native::CameraCollision* camera,
    void*,
    native::CameraVector* position,
    native::CameraVector* target
)
{
    const CameraCollisionView view(camera);
    native::WCollider* collider = nullptr;
    if (CameraBarrierEnabled && CameraBarrierEnabled())
    {
        const auto world = view.GetWorldCollider();
        if (world.IsWritable())
        {
            collider = world.GetNativeObject();
        }
    }
    if (!collider)
    {
        return view.Correct(position, target);
    }
    auto mask = WColliderView(collider).GetExclusionMask();
    const auto savedBit = mask & kBarrierExclusion;
    if (!savedBit)
    {
        mask |= kBarrierExclusion;
        WColliderView(collider).SetExclusionMask(mask);
        ClearCollisionCache(collider);
    }
    // 470FE0h updates the camera's WCollider, then uses its cached candidates
    // for obstruction and ground checks. Both must see the same exclusion.
    const bool result = view.Correct(position, target);
    if (!savedBit)
    {
        mask = WColliderView(collider).GetExclusionMask() & ~kBarrierExclusion;
        WColliderView(collider).SetExclusionMask(mask);
        ClearCollisionCache(collider);
    }
    return result;
}

int CPA_FASTCALL QueryCameraWorld(
    WorldCollisionQuery* query,
    void*,
    CollisionSegment* segment,
    WorldCollisionResult* result,
    int flags
)
{
    const WorldCollisionQueryView view(query);
    if (!CameraBarrierEnabled || !CameraBarrierEnabled())
    {
        return view.Execute(segment, result, flags);
    }
    const auto mask = view.GetExclusionMask();
    const auto savedBit = mask & kBarrierExclusion;
    view.SetExclusionMask(mask | kBarrierExclusion);
    const int hit = view.Execute(segment, result, flags);
    // Keep all mutations made by native code except our temporary mask bit.
    view.SetExclusionMask((view.GetExclusionMask() & ~kBarrierExclusion) | savedBit);
    return hit;
}
} // namespace

bool CPhysicsSystem::HasDirectViewBetween(const Vector3& origin, const Vector3& destination) const
{
    const Vector3 from{origin.x, origin.y + game::world_collision::DriverHeightMeters, origin.z};
    const Vector3 to{destination.x, destination.y + game::world_collision::DriverHeightMeters, destination.z};
    return WorldCollisionQueryView::Trace(
               from,
               to,
               0,
               game::world_collision::VisibilityMask,
               game::world_collision::VisibilityQueryMode
           ) == 0;
}

bool CPhysicsSystem::HasDirectViewOf(const IVehicleView& observer, const IVehicleView& target) const
{
    const auto* from = observer.GetPosition();
    const auto* to = target.GetPosition();
    return from && to && HasDirectViewBetween(*from, *to);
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
    auto* player = currentPlayer.GetNativeObject();
    native::RigidBody* body = nullptr;
    native::WCollider* collider = nullptr;
    if (!GetPlayerCollisionObjects(player, body, collider))
    {
        return false;
    }
    if (m_lease.player != player || m_lease.body != body || m_lease.collider != collider)
    {
        Restore(currentPlayer);
        CaptureLease(player, body, collider);
    }
    ApplyExclusion(body, collider);
    return true;
}

void CPlayerBarrierFilter::CaptureLease(native::ISimable* player, native::RigidBody* body, native::WCollider* collider)
{
    m_lease.player = player;
    m_lease.body = body;
    m_lease.collider = collider;
    m_lease.bodyBit = RigidBodyView(body).GetExclusionMask() & kBarrierExclusion;
    m_lease.colliderBit = WColliderView(collider).GetExclusionMask() & kBarrierExclusion;
}

void CPlayerBarrierFilter::ApplyExclusion(native::RigidBody* body, native::WCollider* collider)
{
    const WColliderView colliderView(collider);
    const RigidBodyView bodyView(body);
    auto bodyMask = bodyView.GetExclusionMask();
    auto colliderMask = colliderView.GetExclusionMask();
    if (!(bodyMask & kBarrierExclusion) || !(colliderMask & kBarrierExclusion))
    {
        bodyMask |= kBarrierExclusion;
        colliderMask |= kBarrierExclusion;
        bodyView.SetExclusionMask(bodyMask);
        colliderView.SetExclusionMask(colliderMask);
        ClearCollisionCache(collider);
    }
}

void CPlayerBarrierFilter::Restore(const ISimableView& currentPlayer)
{
    auto* player = currentPlayer.GetNativeObject();
    native::RigidBody* body = nullptr;
    native::WCollider* collider = nullptr;
    // Reacquire through the live player: the old world may already be destroyed.
    if (m_lease.player && m_lease.player == player && IsSupported() && GetPlayerCollisionObjects(player, body, collider) &&
        m_lease.body == body)
    {
        const RigidBodyView bodyView(body);
        auto mask = bodyView.GetExclusionMask();
        mask = (mask & ~kBarrierExclusion) | m_lease.bodyBit;
        bodyView.SetExclusionMask(mask);
        if (m_lease.collider == collider)
        {
            const WColliderView colliderView(collider);
            auto worldMask = colliderView.GetExclusionMask();
            worldMask = (worldMask & ~kBarrierExclusion) | m_lease.colliderBit;
            colliderView.SetExclusionMask(worldMask);
            ClearCollisionCache(collider);
        }
    }
    m_lease = {};
}

bool CPlayerBarrierFilter::IsAppliedTo(const ISimableView& currentPlayer) const
{
    auto* player = currentPlayer.GetNativeObject();
    native::RigidBody* body = nullptr;
    native::WCollider* collider = nullptr;
    return m_lease.player && m_lease.player == player && GetPlayerCollisionObjects(player, body, collider) && m_lease.body
           == body && m_lease.collider == collider && (RigidBodyView(body).GetExclusionMask() & kBarrierExclusion) && (
               WColliderView(collider).GetExclusionMask() & kBarrierExclusion);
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
            reinterpret_cast<const void*>(&QueryCameraWorld)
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
