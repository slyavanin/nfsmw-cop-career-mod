#include "physics/rigid_body.hpp"
#include "platform/mw05/native.hpp"
#include "platform/platform_constants.hpp"
#include "core/vector3.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/virtual_slots.hpp"

namespace cpa::nfs
{
bool IRigidBodyView::StopMotion() const
{
    void* body = m_body;
    using SetVectorFn = void(CPA_THISCALL*)(void*, const Vector3*);
    const auto setAngular = GameMemory::GetVirtualFunction<SetVectorFn>(body, game::slot::RigidBodySetAngularVelocity);
    const auto setLinear = GameMemory::GetVirtualFunction<SetVectorFn>(body, game::slot::RigidBodySetLinearVelocity);
    if (!setAngular || !setLinear || !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(setAngular)) || !
        GameMemory::IsExecutableAddress(reinterpret_cast<void*>(setLinear)))
    {
        return false;
    }
    constexpr Vector3 zero{};
    // Native 0x68D014..0x68D03D sets angular velocity before linear velocity.
    setAngular(body, &zero);
    setLinear(body, &zero);
    return true;
}

namespace
{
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
} // namespace
bool WColliderView::IsWritable() const
{
    return IsWritableObject(m_object, game::layout::WorldColliderSize);
}

std::uint32_t WColliderView::GetExclusionMask() const
{
    return game::GetField<std::uint32_t>(m_object, game::layout::WorldColliderExclusionMask);
}

void WColliderView::SetExclusionMask(std::uint32_t mask) const
{
    game::GetField<std::uint32_t>(m_object, game::layout::WorldColliderExclusionMask) = mask;
}

void WColliderView::ClearCache() const
{
    using Clear = void(CPA_THISCALL*)(void*);
    GameMemory::GetRebasedFunction<Clear>(game::address::function::ClearWorldColliderCache)(m_object);
}

RigidBodyView RigidBodyView::Find(native::ISimable* player)
{
    // ISimable::GetRigidBody returns the secondary IRigidBody at RigidBody+48h.
    if (!GameMemory::IsReadable(player, game::layout::SimableRigidBody + sizeof(void*)) || GameMemory::GetVirtualFunction<
            void*>(player, game::slot::SimableGetRigidBody) != reinterpret_cast<void*>(GameMemory::Rebase(
            game::address::function::SimableGetRigidBody
        )))
    {
        return RigidBodyView{};
    }
    auto* rigid = game::GetField<std::uint8_t*>(player, game::layout::SimableRigidBody);
    if (reinterpret_cast<std::uintptr_t>(rigid) < game::layout::RigidBodyInterface || GameMemory::GetVirtualFunction<void
            *>(rigid, game::slot::RigidBodyGetSimable) != reinterpret_cast<void*>(GameMemory::Rebase(
            game::address::function::RigidBodyGetSimable
        )))
    {
        return RigidBodyView{};
    }
    auto* body = reinterpret_cast<native::RigidBody*>(rigid - game::layout::RigidBodyInterface);
    if (!IsWritableObject(body, game::layout::RigidBodyExclusionMask + sizeof(std::uint32_t)) || game::GetField<void*>(
            body,
            game::layout::RigidBodySimable
        ) != player)
    {
        return RigidBodyView{};
    }
    return RigidBodyView(body);
}

WColliderView RigidBodyView::GetWorldCollider() const
{
    return WColliderView(
        m_object ? game::GetField<native::WCollider*>(m_object, game::layout::RigidBodyWorldCollider) : nullptr
    );
}

std::uint32_t RigidBodyView::GetExclusionMask() const
{
    return game::GetField<std::uint32_t>(m_object, game::layout::RigidBodyExclusionMask);
}

void RigidBodyView::SetExclusionMask(std::uint32_t mask) const
{
    game::GetField<std::uint32_t>(m_object, game::layout::RigidBodyExclusionMask) = mask;
}
} // namespace cpa::nfs
