#include "vehicle/vehicle_suspension.hpp"
#include "vehicle/vehicle.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/vehicle_suspension.hpp"

namespace cpa::nfs
{
namespace
{
using Profile = game::mw05::VehicleSuspension;
using Set = void(CPA_THISCALL*)(void*, std::uint32_t, std::uint32_t);
using Remove = void(CPA_THISCALL*)(void*, std::uint32_t);
using Commit = void(CPA_THISCALL*)(void*);

std::uint32_t Hash(const char* name)
{
    return GameMemory::GetRebasedFunction<std::uint32_t(CPA_CDECL*)(const char*)>(Profile::Hash)(name);
}

bool Validate(void* vehicle)
{
    return GameMemory::IsReadable(vehicle, Profile::OverridesPending + 1) &&
        reinterpret_cast<std::uintptr_t>(GameMemory::GetExecutableVirtualFunction<Set>(vehicle, 4)) ==
            GameMemory::Rebase(Profile::SetOverride) &&
        reinterpret_cast<std::uintptr_t>(GameMemory::GetExecutableVirtualFunction<Remove>(vehicle, 5)) ==
            GameMemory::Rebase(Profile::RemoveOverride) &&
        reinterpret_cast<std::uintptr_t>(GameMemory::GetExecutableVirtualFunction<Commit>(vehicle, 6)) ==
            GameMemory::Rebase(Profile::CommitOverrides);
}

std::uint32_t Kind()
{
    return *reinterpret_cast<const std::uint32_t*>(GameMemory::Rebase(Profile::SuspensionKind));
}

// The native override map is read only here. Layout: 67D350/6847D0;
// Set/Remove own allocation and the dirty flag. Do not commit someone else's
// pending batch of changes while taking or releasing this override.
bool ReadOverride(void* vehicle, bool& present, std::uint32_t& key)
{
    auto* bytes = static_cast<std::uint8_t*>(vehicle);
    if (!Validate(vehicle) || bytes[Profile::OverridesPending])
        return false;
    auto* sentinel = *reinterpret_cast<std::uint8_t**>(bytes + Profile::OverrideSentinel);
    if (!GameMemory::IsReadable(sentinel, 0x16))
        return false;
    auto* node = *reinterpret_cast<std::uint8_t**>(sentinel + 4);
    const auto kind = Kind();
    for (unsigned depth = 0; depth < 64; ++depth)
    {
        if (node == sentinel)
        {
            present = false;
            key = 0;
            return true;
        }
        if (!GameMemory::IsReadable(node, 0x16) || node[0x15])
            return false;
        const auto nodeKey = *reinterpret_cast<std::uint32_t*>(node + 0x0C);
        if (nodeKey == kind)
        {
            present = true;
            key = *reinterpret_cast<std::uint32_t*>(node + 0x10);
            return true;
        }
        node = *reinterpret_cast<std::uint8_t**>(node + (kind < nodeKey ? 0 : 8));
    }
    return false;
}

bool ReadBehavior(void* vehicle, std::uint32_t& key)
{
    const auto kind = Kind();
    using Get = void*(CPA_THISCALL*)(void*, const std::uint32_t*);
    auto* primary = static_cast<std::uint8_t*>(vehicle) - Profile::VehicleInterface;
    auto* behavior = static_cast<std::uint8_t*>(
        GameMemory::GetRebasedFunction<Get>(Profile::GetBehavior)(primary, &kind));
    if (!GameMemory::IsReadable(behavior, Profile::BehaviorKey + sizeof(key)))
        return false;
    key = *reinterpret_cast<std::uint32_t*>(behavior + Profile::BehaviorKey);
    return true;
}
}

bool VehicleSuspension::IsAvailable()
{
    return GameMemory::MatchesCode(Profile::SetOverride, Profile::SetSignature) &&
        GameMemory::MatchesCode(Profile::RemoveOverride, Profile::RemoveSignature) &&
        GameMemory::MatchesCode(Profile::CommitOverrides, Profile::CommitSignature) &&
        GameMemory::MatchesCode(Profile::GetBehavior, Profile::GetSignature) &&
        GameMemory::MatchesCode(Profile::Hash, Profile::HashSignature) &&
        GameMemory::IsReadable(reinterpret_cast<void*>(GameMemory::Rebase(Profile::SuspensionKind)));
}

bool VehicleSuspension::EnableTireDamage(const IVehicleView& vehicle, TireSuspensionOverride& state)
{
    auto* native = vehicle.GetNativeObject();
    bool present = false;
    std::uint32_t previous = 0, current = 0;
    if (!ReadOverride(native, present, previous) || !ReadBehavior(native, current))
        return false;
    const auto racer = Hash("SuspensionRacer");
    if (current == racer)
        return true;
    // Preserve custom suspension models and never overwrite a later owner.
    if (state.owned || current != Hash("SuspensionSimple"))
        return false;
    state.previousPresent = present;
    state.previousKey = previous;
    state.owned = true;
    GameMemory::GetRebasedFunction<Set>(Profile::SetOverride)(native, Kind(), racer);
    // 688370 -> 6863B0 -> 685240 preserves motion; 684BB0 retains unchanged
    // components. Use the native component lifecycle, not a vtable/field swap.
    GameMemory::GetRebasedFunction<Commit>(Profile::CommitOverrides)(native);
    return ReadBehavior(native, current) && current == racer;
}

bool VehicleSuspension::Restore(const IVehicleView& vehicle, TireSuspensionOverride& state)
{
    if (!state.owned)
        return true;
    auto* native = vehicle.GetNativeObject();
    bool present = false;
    std::uint32_t current = 0;
    if (!ReadOverride(native, present, current))
        return false;
    if (present && current == Hash("SuspensionRacer"))
    {
        if (state.previousPresent)
            GameMemory::GetRebasedFunction<Set>(Profile::SetOverride)(native, Kind(), state.previousKey);
        else
            GameMemory::GetRebasedFunction<Remove>(Profile::RemoveOverride)(native, Kind());
        GameMemory::GetRebasedFunction<Commit>(Profile::CommitOverrides)(native);
        if (!ReadOverride(native, present, current) || present != state.previousPresent ||
            (present && current != state.previousKey))
            return false;
    }
    state = {};
    return true;
}
}
