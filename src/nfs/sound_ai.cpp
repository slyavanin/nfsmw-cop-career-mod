#include "nfs/sound_ai.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/executable_profile.hpp"
#include "nfs/game_memory.hpp"

namespace cpa::nfs {
namespace {

using ActivityObjectFn = bool(CPA_THISCALL*)(void*, void*);
using AddNewCopFn = void(CPA_THISCALL*)(void*, void*);
using RemoveCopFn =
    void(CPA_THISCALL*)(void*, std::uint32_t);

constexpr int kMaximumVoiceActors = 64;

}  // namespace

bool SoundAiFacade::IsUsableInterface(void* object) {
    if (!GameMemory::IsReadable(object, sizeof(void*) * 2)) {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(object);
    void* comOwner = *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(object) + sizeof(void*));
    return GameMemory::IsReadable(table) &&
        GameMemory::IsExecutableAddress(table[0]) &&
        GameMemory::IsReadable(comOwner);
}

void* SoundAiFacade::ResolveActivity(void* copManager) const {
    if (!GameMemory::IsReadable(
            copManager,
            game::layout::CopManagerSpeechActivity +
                sizeof(void*))) {
        return nullptr;
    }
    void* activity = game::Field<void*>(
        copManager, game::layout::CopManagerSpeechActivity);
    return IsSupportedActivity(activity) ? activity : nullptr;
}

void* SoundAiFacade::ResolvePrimary(void* activity) const {
    if (!IsSupportedActivity(activity)) return nullptr;
    auto* primary = static_cast<std::uint8_t*>(activity) -
        game::layout::SoundAiActivityInterface;
    return IsSupportedPrimary(primary) ? primary : nullptr;
}

bool SoundAiFacade::IsSupportedActivity(void* activity) const {
    if (!GameMemory::IsReadable(activity)) return false;
    auto** table = *reinterpret_cast<void***>(activity);
    if (table != reinterpret_cast<void**>(
                     GameMemory::Rebase(game::address::vtable::SoundAiActivity)) ||
        !GameMemory::IsReadable(
            table + game::slot::ActivityDetach,
            sizeof(void*))) {
        return false;
    }
    return table[game::slot::ActivityAttach] ==
               reinterpret_cast<void*>(
                   GameMemory::Rebase(
                       game::address::function::
                           SoundAiActivityAttach)) &&
           table[game::slot::ActivityDetach] ==
               reinterpret_cast<void*>(
                   GameMemory::Rebase(
                       game::address::function::
                           SoundAiActivityDetach)) &&
           GameMemory::IsExecutableAddress(
               table[game::slot::ActivityAttach]) &&
           GameMemory::IsExecutableAddress(
               table[game::slot::ActivityDetach]);
}

bool SoundAiFacade::IsSupportedPrimary(void* soundAi) const {
    if (!GameMemory::IsReadable(
            soundAi,
            game::layout::SoundAiPursuitState +
                sizeof(std::uint32_t))) {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(soundAi);
    if (table != reinterpret_cast<void**>(
                     GameMemory::Rebase(
                         game::address::vtable::SoundAi))) {
        return false;
    }
    auto* activity = static_cast<std::uint8_t*>(soundAi) +
        game::layout::SoundAiActivityInterface;
    return IsSupportedActivity(activity);
}

bool SoundAiFacade::AttachObject(
    void* activity, void* object) const {
    if (!IsSupportedActivity(activity) ||
        !IsUsableInterface(object)) {
        return false;
    }
    const auto attach = GameMemory::VirtualFunction<ActivityObjectFn>(
        activity, game::slot::ActivityAttach);
    return attach && attach(activity, object);
}

bool SoundAiFacade::DetachObject(
    void* activity, void* object) const {
    if (!IsSupportedActivity(activity) ||
        !IsUsableInterface(object)) {
        return false;
    }
    const auto detach = GameMemory::VirtualFunction<ActivityObjectFn>(
        activity, game::slot::ActivityDetach);
    return detach && detach(activity, object);
}

bool SoundAiFacade::ReadVoiceActors(
    void* activity, VoiceActorPair** begin,
    VoiceActorPair** end) const {
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi) return false;

    auto* first = game::Field<VoiceActorPair*>(
        soundAi, game::layout::SoundAiActorMapBegin);
    auto* last = game::Field<VoiceActorPair*>(
        soundAi, game::layout::SoundAiActorMapEnd);
    auto* capacity = game::Field<VoiceActorPair*>(
        soundAi, game::layout::SoundAiActorMapCapacity);
    if (!first && !last && !capacity) {
        if (begin) *begin = nullptr;
        if (end) *end = nullptr;
        return true;
    }
    if (!first || last < first || capacity < last) {
        return false;
    }

    const auto count = last - first;
    const auto capacityCount = capacity - first;
    if (count < 0 || count > kMaximumVoiceActors ||
        capacityCount < count ||
        capacityCount > kMaximumVoiceActors) {
        return false;
    }
    if (count > 0 &&
        !GameMemory::IsReadable(
            first,
            static_cast<std::size_t>(count) *
                sizeof(VoiceActorPair))) {
        return false;
    }
    if (begin) *begin = first;
    if (end) *end = last;
    return true;
}

int SoundAiFacade::VoiceActorCount(void* activity) const {
    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end)) {
        return -1;
    }
    return begin ? static_cast<int>(end - begin) : 0;
}

bool SoundAiFacade::HasVoiceActor(
    void* activity, std::uint32_t actorId) const {
    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end)) {
        return false;
    }
    for (auto* pair = begin; pair && pair != end; ++pair) {
        if (pair->unitId == actorId &&
            GameMemory::IsReadable(pair->actor)) {
            return true;
        }
    }
    return false;
}

bool SoundAiFacade::IsSupportedNativeFunction(
    std::uintptr_t preferredAddress,
    const std::uint8_t* expected,
    std::size_t expectedSize) {
    const auto* function =
        reinterpret_cast<const std::uint8_t*>(
            GameMemory::Rebase(preferredAddress));
    return expected && expectedSize > 0 &&
        GameMemory::IsExecutableAddress(function) &&
        GameMemory::IsReadable(function, expectedSize) &&
        std::memcmp(function, expected, expectedSize) == 0;
}

SoundAiVoiceActorUpdate
SoundAiFacade::AddPoliceVoiceActor(
    void* activity, void* vehicle) const {
    SoundAiVoiceActorUpdate update{};
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi || !IsUsableInterface(vehicle)) {
        return update;
    }

    VoiceActorPair* beforeBegin = nullptr;
    VoiceActorPair* beforeEnd = nullptr;
    if (!ReadVoiceActors(
            activity, &beforeBegin, &beforeEnd)) {
        return update;
    }
    update.actorsBefore =
        beforeBegin
            ? static_cast<int>(beforeEnd - beforeBegin)
            : 0;
    if (!IsSupportedNativeFunction(
            game::address::function::SoundAiAddNewCop,
            profile::kExpectedSoundAiAddNewCopPrologue,
            sizeof(
                profile::kExpectedSoundAiAddNewCopPrologue))) {
        return update;
    }

    std::uint32_t previousIds[kMaximumVoiceActors]{};
    for (int index = 0;
         index < update.actorsBefore; ++index) {
        previousIds[index] =
            beforeBegin[index].unitId;
    }

    update.attempted = true;
    const auto addNewCop =
        reinterpret_cast<AddNewCopFn>(
            GameMemory::Rebase(
                game::address::function::SoundAiAddNewCop));
    addNewCop(soundAi, vehicle);

    VoiceActorPair* afterBegin = nullptr;
    VoiceActorPair* afterEnd = nullptr;
    if (!ReadVoiceActors(
            activity, &afterBegin, &afterEnd)) {
        return update;
    }
    update.actorsAfter =
        afterBegin
            ? static_cast<int>(afterEnd - afterBegin)
            : 0;

    // AddNewCop stores the resulting EAXCop in mLatestCop after inserting
    // {unitId, actor} into its map. Matching the actor pointer gives us the
    // exact ID even if the native call reused an existing entry.
    void* latestActor = game::Field<void*>(
        soundAi, game::layout::SoundAiLatestCop);
    if (GameMemory::IsReadable(latestActor)) {
        for (auto* pair = afterBegin;
             pair && pair != afterEnd; ++pair) {
            if (pair->actor == latestActor) {
                update.succeeded = true;
                update.actorId = pair->unitId;
                update.actor = pair->actor;
                return update;
            }
        }
    }

    // Compatibility fallback: accept exactly one newly inserted native ID.
    std::uint32_t insertedId = 0;
    void* insertedActor = nullptr;
    int insertedCount = 0;
    for (auto* pair = afterBegin;
         pair && pair != afterEnd; ++pair) {
        bool existed = false;
        for (int index = 0;
             index < update.actorsBefore; ++index) {
            if (previousIds[index] == pair->unitId) {
                existed = true;
                break;
            }
        }
        if (!existed && GameMemory::IsReadable(pair->actor)) {
            insertedId = pair->unitId;
            insertedActor = pair->actor;
            ++insertedCount;
        }
    }
    if (insertedCount == 1) {
        update.succeeded = true;
        update.actorId = insertedId;
        update.actor = insertedActor;
    }
    return update;
}

bool SoundAiFacade::RemovePoliceVoiceActor(
    void* activity, std::uint32_t actorId) const {
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi) return false;
    if (!HasVoiceActor(activity, actorId)) return true;
    if (!IsSupportedNativeFunction(
            game::address::function::SoundAiRemoveCop,
            profile::kExpectedSoundAiRemoveCopPrologue,
            sizeof(
                profile::kExpectedSoundAiRemoveCopPrologue))) {
        return false;
    }
    const auto removeCop =
        reinterpret_cast<RemoveCopFn>(
            GameMemory::Rebase(
                game::address::function::SoundAiRemoveCop));
    removeCop(soundAi, actorId);
    return !HasVoiceActor(activity, actorId);
}

}  // namespace cpa::nfs
