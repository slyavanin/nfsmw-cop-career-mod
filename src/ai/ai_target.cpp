#include "ai/ai_target.hpp"
#include "platform/sdk.hpp"

#include <NFSMODSDK/Game.MW05/MW05.h>

namespace cpa::nfs
{
namespace
{
using ConstructAiTargetFn = native::AITarget*(NFSMOD_THISCALL*)(native::AITarget*, native::ISimable*);
using DestroyAiTargetFn = void(NFSMOD_THISCALL*)(native::AITarget*);
} // namespace

CAITarget::CAITarget(NativeType* pNativeTarget) :
    m_pNativeTarget(pNativeTarget)
{
}

bool CAITarget::IsValid() const
{
    return GameMemory::IsReadable(m_pNativeTarget, mw05::layout::PursuitTargetActive + sizeof(std::uint8_t));
}

CAITarget::NativeType* CAITarget::GetNativeObject() const
{
    return IsValid() ? m_pNativeTarget : nullptr;
}

NFSMODSDK::MW05::ISimable* CAITarget::GetSimable() const
{
    if (!GameMemory::IsReadable(m_pNativeTarget, mw05::layout::PursuitTargetSimable + sizeof(void*)))
    {
        return nullptr;
    }
    return mw05::GetField<native::ISimable*>(m_pNativeTarget, mw05::layout::PursuitTargetSimable);
}

bool CAITarget::IsActive() const
{
    return IsValid() && mw05::GetField<std::uint8_t>(m_pNativeTarget, mw05::layout::PursuitTargetActive) != 0;
}

AITargetKind CAITarget::GetKind() const
{
    if (!IsValid())
    {
        return AITargetKind::Unknown;
    }
    if (!IsActive())
    {
        return AITargetKind::None;
    }
    return GetSimable() ? AITargetKind::Object : AITargetKind::Position;
}

bool CAITarget::ReadPosition(Vector3& position) const
{
    position = {};
    if (!IsActive())
    {
        return false;
    }
    position = mw05::GetField<Vector3>(m_pNativeTarget, mw05::layout::PursuitTargetPosition);
    return true;
}

void CAITarget::Acquire(native::ISimable* pSimable) const
{
    if (!IsValid() || !pSimable || GetSimable() == pSimable)
    {
        return;
    }
    using Function = void(NFSMOD_THISCALL*)(native::AITarget*, native::ISimable*);
    const auto function = reinterpret_cast<Function>(GameMemory::Rebase(mw05::address::function::AcquirePursuitTarget));
    if (GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)))
    {
        function(m_pNativeTarget, pSimable);
    }
}

void CAITarget::Clear() const
{
    if (!IsValid())
    {
        return;
    }
    using Function = void(NFSMOD_THISCALL*)(native::AITarget*);
    const auto function = reinterpret_cast<Function>(GameMemory::Rebase(mw05::address::function::ClearPursuitTarget));
    if (GameMemory::IsExecutableAddress(reinterpret_cast<void*>(function)))
    {
        function(m_pNativeTarget);
    }
}

bool CAITarget::BindOwner(native::ISimable* playerSimable)
{
    if (!GameMemory::IsReadable(playerSimable))
    {
        return false;
    }
    if (IsBoundTo(playerSimable))
    {
        return true;
    }

    Reset();
    const auto construct = reinterpret_cast<ConstructAiTargetFn>(GameMemory::Rebase(
        mw05::address::function::ConstructAiTarget
    ));
    if (!construct)
    {
        return false;
    }

    auto* target = reinterpret_cast<native::AITarget*>(storage_.data());
    if (construct(target, playerSimable) != target)
    {
        return false;
    }
    m_pNativeTarget = target;
    owner_ = playerSimable;
    constructed_ = true;
    return true;
}

void CAITarget::Reset()
{
    if (!constructed_)
    {
        m_pNativeTarget = nullptr;
        owner_ = nullptr;
        return;
    }

    auto* target = reinterpret_cast<native::AITarget*>(storage_.data());
    if (IsActive())
    {
        Clear();
    }
    const auto destroy = reinterpret_cast<DestroyAiTargetFn>(GameMemory::Rebase(
        mw05::address::function::DestroyAiTarget
    ));
    if (destroy)
    {
        destroy(target);
    }
    storage_.fill(0);
    m_pNativeTarget = nullptr;
    owner_ = nullptr;
    constructed_ = false;
}

native::ISimable* CAITarget::GetOwner() const
{
    return owner_;
}

bool CAITarget::IsBoundTo(native::ISimable* playerSimable) const
{
    return constructed_ && owner_ == playerSimable;
}
} // namespace cpa::nfs
