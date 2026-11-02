#include "physics/rigid_body.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include "platform/platform_constants.hpp"
#include "core/vector3.hpp"

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/VirtualSlots.h>

namespace cpa::nfs
{
bool IRigidBodyView::StopMotion() const
{
    void* body = m_body;
    using SetVectorFn = void(NFSMOD_THISCALL*)(void*, const Vector3*);
    const auto setAngular = GameMemory::GetVirtualFunction<SetVectorFn>(body, mw05::slot::RigidBodySetAngularVelocity);
    const auto setLinear = GameMemory::GetVirtualFunction<SetVectorFn>(body, mw05::slot::RigidBodySetLinearVelocity);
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
    return IsWritableObject(m_object, mw05::layout::WorldColliderSize);
}

std::uint32_t WColliderView::GetExclusionMask() const
{
    return mw05::GetField<std::uint32_t>(m_object, mw05::layout::WorldColliderExclusionMask);
}

void WColliderView::SetExclusionMask(std::uint32_t mask) const
{
    mw05::GetField<std::uint32_t>(m_object, mw05::layout::WorldColliderExclusionMask) = mask;
}

void WColliderView::ClearCache() const
{
    using Clear = void(NFSMOD_THISCALL*)(void*);
    GameMemory::GetRebasedFunction<Clear>(mw05::address::function::ClearWorldColliderCache)(m_object);
}

RigidBodyView RigidBodyView::Find(native::ISimable* player)
{
    // ISimable::GetRigidBody returns the secondary IRigidBody at RigidBody+48h.
    if (!GameMemory::IsReadable(player, mw05::layout::SimableRigidBody + sizeof(void*)) || GameMemory::GetVirtualFunction<
            void*>(player, mw05::slot::SimableGetRigidBody) != reinterpret_cast<void*>(GameMemory::Rebase(
            mw05::address::function::SimableGetRigidBody
        )))
    {
        return RigidBodyView{};
    }
    auto* rigid = mw05::GetField<std::uint8_t*>(player, mw05::layout::SimableRigidBody);
    if (reinterpret_cast<std::uintptr_t>(rigid) < mw05::layout::RigidBodyInterface || GameMemory::GetVirtualFunction<void
            *>(rigid, mw05::slot::RigidBodyGetSimable) != reinterpret_cast<void*>(GameMemory::Rebase(
            mw05::address::function::RigidBodyGetSimable
        )))
    {
        return RigidBodyView{};
    }
    auto* body = reinterpret_cast<native::RigidBody*>(rigid - mw05::layout::RigidBodyInterface);
    if (!IsWritableObject(body, mw05::layout::RigidBodyExclusionMask + sizeof(std::uint32_t)) || mw05::GetField<void*>(
            body,
            mw05::layout::RigidBodySimable
        ) != player)
    {
        return RigidBodyView{};
    }
    return RigidBodyView(body);
}

WColliderView RigidBodyView::GetWorldCollider() const
{
    return WColliderView(
        m_object ? mw05::GetField<native::WCollider*>(m_object, mw05::layout::RigidBodyWorldCollider) : nullptr
    );
}

std::uint32_t RigidBodyView::GetExclusionMask() const
{
    return mw05::GetField<std::uint32_t>(m_object, mw05::layout::RigidBodyExclusionMask);
}

void RigidBodyView::SetExclusionMask(std::uint32_t mask) const
{
    mw05::GetField<std::uint32_t>(m_object, mw05::layout::RigidBodyExclusionMask) = mask;
}
} // namespace cpa::nfs
