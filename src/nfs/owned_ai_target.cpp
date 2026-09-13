#include "nfs/owned_ai_target.hpp"
#include "nfs/mw05/types.hpp"

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/pursuit.hpp"

namespace cpa::nfs
{
namespace
{
using ConstructAiTargetFn = native::AITarget*(CPA_THISCALL*)(native::AITarget*, native::ISimable*);
using DestroyAiTargetFn = void(CPA_THISCALL*)(native::AITarget*);
} // namespace

bool OwnedAITarget::BindOwner(native::ISimable* playerSimable)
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
        game::address::function::ConstructAiTarget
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
    owner_ = playerSimable;
    constructed_ = true;
    return true;
}

void OwnedAITarget::Reset()
{
    if (!constructed_)
    {
        owner_ = nullptr;
        return;
    }

    auto* target = reinterpret_cast<native::AITarget*>(storage_.data());
    const AITargetView aiTarget(target);
    if (aiTarget.IsActive())
    {
        aiTarget.Clear();
    }
    const auto destroy = reinterpret_cast<DestroyAiTargetFn>(GameMemory::Rebase(
        game::address::function::DestroyAiTarget
    ));
    if (destroy)
    {
        destroy(target);
    }
    storage_.fill(0);
    owner_ = nullptr;
    constructed_ = false;
}

native::AITarget* OwnedAITarget::Get()
{
    return constructed_ ? reinterpret_cast<native::AITarget*>(storage_.data()) : nullptr;
}

const native::AITarget* OwnedAITarget::Get() const
{
    return constructed_ ? reinterpret_cast<const native::AITarget*>(storage_.data()) : nullptr;
}

native::ISimable* OwnedAITarget::Owner() const
{
    return owner_;
}

bool OwnedAITarget::IsBoundTo(native::ISimable* playerSimable) const
{
    return constructed_ && owner_ == playerSimable;
}
} // namespace cpa::nfs
