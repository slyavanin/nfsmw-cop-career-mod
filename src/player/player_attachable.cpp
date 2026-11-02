#include "platform/sdk.hpp"
#include "player/player_attachable.hpp"
#include <NFSMODSDK/Game.MW05/VirtualSlots.h>

#include <algorithm>

namespace cpa
{
PlayerAttachableAdapter::PlayerAttachableAdapter() :
    vtable(GetNativeVtable().data())
{
}

void PlayerAttachableAdapter::SetComObject(native::SimObject* owner)
{
    if (comObject == owner)
    {
        return;
    }
    Reset();
    comObject = owner;
}

void PlayerAttachableAdapter::Reset()
{
    activities_.fill(nullptr);
    activityCount_ = 0;
    comObject = nullptr;
}

bool PlayerAttachableAdapter::AttachActivity(native::IActivity* activity)
{
    if (!activity || !comObject)
    {
        return false;
    }
    if (ContainsActivity(activity))
    {
        return true;
    }
    if (activityCount_ >= activities_.size())
    {
        return false;
    }
    activities_[activityCount_++] = activity;
    return true;
}

bool PlayerAttachableAdapter::DetachActivity(native::IActivity* activity)
{
    if (!activity)
    {
        return false;
    }
    const auto end = activities_.begin() + static_cast<std::ptrdiff_t>(activityCount_);
    const auto found = std::find(activities_.begin(), end, activity);
    if (found == end)
    {
        return false;
    }
    std::move(found + 1, end, found);
    --activityCount_;
    activities_[activityCount_] = nullptr;
    return true;
}

bool PlayerAttachableAdapter::ContainsActivity(native::IActivity* activity) const
{
    const auto end = activities_.begin() + static_cast<std::ptrdiff_t>(activityCount_);
    return activity && std::find(activities_.begin(), end, activity) != end;
}

std::size_t PlayerAttachableAdapter::GetActivityCount() const
{
    return activityCount_;
}

void* NFSMOD_THISCALL PlayerAttachableAdapter::DestroyNative(PlayerAttachableAdapter* self, unsigned)
{
    return self;
}

bool NFSMOD_THISCALL PlayerAttachableAdapter::AttachNative(PlayerAttachableAdapter* self, native::IActivity* activity)
{
    return self->AttachActivity(activity);
}

bool NFSMOD_THISCALL PlayerAttachableAdapter::DetachNative(PlayerAttachableAdapter* self, native::IActivity* activity)
{
    return self->DetachActivity(activity);
}

bool NFSMOD_THISCALL PlayerAttachableAdapter::ContainsNative(PlayerAttachableAdapter* self, native::IActivity* activity)
{
    return self->ContainsActivity(activity);
}

std::array<void*, mw05::slot::AttachableVirtualCount>& PlayerAttachableAdapter::GetNativeVtable()
{
    static std::array<void*, mw05::slot::AttachableVirtualCount> table = {
        reinterpret_cast<void*>(&DestroyNative),
        reinterpret_cast<void*>(&AttachNative),
        reinterpret_cast<void*>(&DetachNative),
        reinterpret_cast<void*>(&ContainsNative),
    };
    return table;
}
} // namespace cpa
