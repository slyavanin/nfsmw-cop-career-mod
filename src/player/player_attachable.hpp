#pragma once
#include "platform/sdk.hpp"


#include <NFSMODSDK/Game.MW05/VirtualSlots.h>

#include <array>
#include <cstddef>
#include <type_traits>


namespace cpa
{
// Sidecar implementation of Sim::IAttachable for PlayerCar. Native
// activities use this interface to complete a bidirectional attachment
// handshake before invoking their own OnAttached/OnDetached callbacks.
class PlayerAttachableAdapter
{
public:
    static constexpr std::size_t MaximumActivities = 8;

    PlayerAttachableAdapter();

    void SetComObject(native::SimObject* owner);
    void Reset();

    bool AttachActivity(native::IActivity* activity);
    bool DetachActivity(native::IActivity* activity);
    bool ContainsActivity(native::IActivity* activity) const;
    std::size_t GetActivityCount() const;

private:
    static void* NFSMOD_THISCALL DestroyNative(PlayerAttachableAdapter* self, unsigned flags);
    static bool NFSMOD_THISCALL AttachNative(PlayerAttachableAdapter* self, native::IActivity* activity);
    static bool NFSMOD_THISCALL DetachNative(PlayerAttachableAdapter* self, native::IActivity* activity);
    static bool NFSMOD_THISCALL ContainsNative(PlayerAttachableAdapter* self, native::IActivity* activity);
    static std::array<void*, mw05::slot::AttachableVirtualCount>& GetNativeVtable();

public:
    // Native ABI: vtable and COM owner must be the first two fields.
    void** vtable = nullptr;
    native::SimObject* comObject = nullptr;

    // Internal bookkeeping follows the ABI prefix. Keep all data members at
    // one access level so the type remains standard-layout.
    std::array<native::IActivity*, MaximumActivities> activities_{};
    std::size_t activityCount_ = 0;
};

static_assert(std::is_standard_layout_v<PlayerAttachableAdapter>);
static_assert(offsetof(PlayerAttachableAdapter, vtable) == 0);
static_assert(offsetof(PlayerAttachableAdapter, comObject) == sizeof(void*));
} // namespace cpa
