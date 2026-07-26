#include "nfs/sound_ai.hpp"

#include <cstdint>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs {
namespace {

using ActivityVehicleFn = bool(CPA_THISCALL*)(void*, void*);

bool IsUsableInterface(void* object) {
    if (!IsReadable(object, sizeof(void*) * 2)) {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(object);
    void* comOwner = *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(object) + sizeof(void*));
    return IsReadable(table) &&
        IsExecutableAddress(table[0]) &&
        IsReadable(comOwner);
}

}  // namespace

void* SoundAiFacade::ResolveActivity(void* copManager) const {
    if (!IsReadable(
            copManager,
            game::layout::CopManagerSpeechActivity +
                sizeof(void*))) {
        return nullptr;
    }
    void* activity = game::Field<void*>(
        copManager, game::layout::CopManagerSpeechActivity);
    return IsSupportedActivity(activity) ? activity : nullptr;
}

bool SoundAiFacade::IsSupportedActivity(void* activity) const {
    if (!IsReadable(activity)) return false;
    auto** table = *reinterpret_cast<void***>(activity);
    if (table != reinterpret_cast<void**>(
                     Rebase(game::address::vtable::SoundAiActivity)) ||
        !IsReadable(
            table + game::slot::ActivityDetach,
            sizeof(void*))) {
        return false;
    }
    return table[game::slot::ActivityAttach] ==
               reinterpret_cast<void*>(
                   Rebase(
                       game::address::function::
                           SoundAiActivityAttach)) &&
           table[game::slot::ActivityDetach] ==
               reinterpret_cast<void*>(
                   Rebase(
                       game::address::function::
                           SoundAiActivityDetach)) &&
           IsExecutableAddress(
               table[game::slot::ActivityAttach]) &&
           IsExecutableAddress(
               table[game::slot::ActivityDetach]);
}

bool SoundAiFacade::AttachVehicle(
    void* activity, void* vehicle) const {
    if (!IsSupportedActivity(activity) ||
        !IsUsableInterface(vehicle)) {
        return false;
    }
    const auto attach = VirtualFunction<ActivityVehicleFn>(
        activity, game::slot::ActivityAttach);
    return attach && attach(activity, vehicle);
}

bool SoundAiFacade::DetachVehicle(
    void* activity, void* vehicle) const {
    if (!IsSupportedActivity(activity) ||
        !IsUsableInterface(vehicle)) {
        return false;
    }
    const auto detach = VirtualFunction<ActivityVehicleFn>(
        activity, game::slot::ActivityDetach);
    return detach && detach(activity, vehicle);
}

}  // namespace cpa::nfs
