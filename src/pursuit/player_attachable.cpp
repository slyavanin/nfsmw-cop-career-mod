#include "pursuit/player_attachable.hpp"

#include <algorithm>
#include <array>

#include "core/calling_conventions.hpp"

namespace cpa {
namespace {

void* CPA_THISCALL Destroy(
    PlayerAttachableAdapter* self, unsigned) {
    return self;
}

bool CPA_THISCALL Attach(
    PlayerAttachableAdapter* self, void* activity) {
    return self->AttachActivity(activity);
}

bool CPA_THISCALL Detach(
    PlayerAttachableAdapter* self, void* activity) {
    return self->DetachActivity(activity);
}

bool CPA_THISCALL Contains(
    PlayerAttachableAdapter* self, void* activity) {
    return self->ContainsActivity(activity);
}

std::array<void*, 4> g_vtable = {
    reinterpret_cast<void*>(&Destroy),
    reinterpret_cast<void*>(&Attach),
    reinterpret_cast<void*>(&Detach),
    reinterpret_cast<void*>(&Contains),
};

}  // namespace

PlayerAttachableAdapter::PlayerAttachableAdapter()
    : vtable(g_vtable.data()) {}

void PlayerAttachableAdapter::SetComObject(void* owner) {
    if (comObject == owner) return;
    Reset();
    comObject = owner;
}

void PlayerAttachableAdapter::Reset() {
    activities_.fill(nullptr);
    activityCount_ = 0;
    comObject = nullptr;
}

bool PlayerAttachableAdapter::AttachActivity(
    void* activity) {
    if (!activity || !comObject) return false;
    if (ContainsActivity(activity)) return true;
    if (activityCount_ >= activities_.size()) {
        return false;
    }
    activities_[activityCount_++] = activity;
    return true;
}

bool PlayerAttachableAdapter::DetachActivity(
    void* activity) {
    if (!activity) return false;
    const auto end =
        activities_.begin() +
        static_cast<std::ptrdiff_t>(activityCount_);
    const auto found =
        std::find(activities_.begin(), end, activity);
    if (found == end) return false;
    std::move(found + 1, end, found);
    --activityCount_;
    activities_[activityCount_] = nullptr;
    return true;
}

bool PlayerAttachableAdapter::ContainsActivity(
    void* activity) const {
    const auto end =
        activities_.begin() +
        static_cast<std::ptrdiff_t>(activityCount_);
    return activity &&
        std::find(activities_.begin(), end, activity) != end;
}

std::size_t PlayerAttachableAdapter::ActivityCount() const {
    return activityCount_;
}

}  // namespace cpa
