#pragma once

#include "nfs/mw05/virtual_slots.hpp"

#include <array>
#include <cstddef>
#include <type_traits>

#include "core/calling_conventions.hpp"

namespace cpa {

// Sidecar implementation of Sim::IAttachable for PlayerCar. Native
// activities use this interface to complete a bidirectional attachment
// handshake before invoking their own OnAttached/OnDetached callbacks.
class PlayerAttachableAdapter {
public:
    static constexpr std::size_t MaximumActivities = 8;

    PlayerAttachableAdapter();

    void SetComObject(void* owner);
    void Reset();

    bool AttachActivity(void* activity);
    bool DetachActivity(void* activity);
    bool ContainsActivity(void* activity) const;
    std::size_t ActivityCount() const;

private:
    static void* CPA_THISCALL DestroyNative(
        PlayerAttachableAdapter* self, unsigned flags);
    static bool CPA_THISCALL AttachNative(
        PlayerAttachableAdapter* self, void* activity);
    static bool CPA_THISCALL DetachNative(
        PlayerAttachableAdapter* self, void* activity);
    static bool CPA_THISCALL ContainsNative(
        PlayerAttachableAdapter* self, void* activity);
    static std::array<void*, game::slot::AttachableVirtualCount>& NativeVtable();

public:
    // Native ABI: vtable and COM owner must be the first two fields.
    void** vtable = nullptr;
    void* comObject = nullptr;

    // Internal bookkeeping follows the ABI prefix. Keep all data members at
    // one access level so the type remains standard-layout.
    std::array<void*, MaximumActivities> activities_{};
    std::size_t activityCount_ = 0;
};

static_assert(std::is_standard_layout_v<PlayerAttachableAdapter>);
static_assert(offsetof(PlayerAttachableAdapter, vtable) == 0);
static_assert(
    offsetof(PlayerAttachableAdapter, comObject) == sizeof(void*));

}  // namespace cpa
