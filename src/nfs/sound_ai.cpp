#include "nfs/sound_ai.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/cop_manager.hpp"
#include "nfs/executable_profile.hpp"
#include "nfs/game_memory.hpp"
#include "nfs/pursuit.hpp"

namespace cpa::nfs {
namespace {

using ActivityObjectFn = bool(CPA_THISCALL*)(void*, void*);
using GetInterfaceHandleFn = void*(CPA_CDECL*)();
using FindInterfaceFn = void*(CPA_THISCALL*)(void*, void*);
using AddNewCopFn = void(CPA_THISCALL*)(void*, void*);
using RemoveCopFn =
    void(CPA_THISCALL*)(void*, std::uint32_t);
using MessageAiPerpBustedFn =
    void(CPA_THISCALL*)(void*, const void*);
using MakeLeaderFn =
    bool(CPA_THISCALL*)(void*, void*);
using UpdateStrategyFlowFn =
    void(CPA_THISCALL*)(void*);
using SetupBullhornFn =
    void(CPA_THISCALL*)(void*);
using AttemptVehicleStopFn =
    void(CPA_THISCALL*)(void*);
using ReportSuspectManeuverFn =
    void(CPA_THISCALL*)(void*);
using ReportVisualContactFn =
    void(CPA_THISCALL*)(void*);

constexpr int kMaximumVoiceActors = 64;
constexpr int kMaximumActivityObjects = 256;

// Sim::IActivity is a secondary interface. Its +0x18 field points at the
// shared activity implementation whose intrusive object list begins at +0x08.
// Each list node stores the resolved Sim::IAttachable at +0x08. These offsets
// are the exact fields walked by Sim::Activity::Attach/Detach at
// speed.exe 0x006FBF80/0x006FC060.
constexpr std::size_t kActivityImplementation = 0x18u;
constexpr std::size_t kActivityObjectList = 0x08u;
constexpr std::size_t kActivityObjectCount = 0x0Cu;
constexpr std::size_t kActivityNodeNext = 0x00u;
constexpr std::size_t kActivityNodeAttachable = 0x08u;

void* ResolveObjectAttachable(void* object) {
    if (!GameMemory::IsReadable(
            object, sizeof(void*) * 2)) {
        return nullptr;
    }
    void* comObject = *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(object) +
        sizeof(void*));
    if (!GameMemory::IsReadable(comObject)) {
        return nullptr;
    }

    const auto getHandle =
        reinterpret_cast<GetInterfaceHandleFn>(
            GameMemory::Rebase(
                game::address::function::
                    GetAttachableInterfaceHandle));
    const auto findInterface =
        reinterpret_cast<FindInterfaceFn>(
            GameMemory::Rebase(
                game::address::function::FindInterface));
    return getHandle && findInterface
        ? findInterface(comObject, getHandle())
        : nullptr;
}

}  // namespace

bool SoundAiFacade::IsActivePursuitFocus(int focus) {
    return focus == game::layout::SoundAiFocusPursuit ||
        focus == game::layout::SoundAiFocusStrategy ||
        focus == game::layout::SoundAiFocusAnytime;
}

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
    void* activity =
        CAICopManager(copManager).
            GetSpeechActivity();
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
            game::layout::SoundAiObjectSize)) {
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

bool SoundAiFacade::IsSupportedVoiceActor(void* actor) const {
    if (!GameMemory::IsReadable(
            actor,
            game::layout::EaxCopObjectSize)) {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(actor);
    return table == reinterpret_cast<void**>(
               GameMemory::Rebase(
                   game::address::vtable::EaxCop)) &&
        GameMemory::IsReadable(
            table,
            game::slot::EaxCopMethodCount * sizeof(void*));
}

std::uintptr_t SoundAiFacade::GetVoiceMethodAddress(
    void* actor, std::size_t slot) const {
    if (slot >= game::slot::EaxCopMethodCount ||
        !IsSupportedVoiceActor(actor)) {
        return 0;
    }
    auto** table = *reinterpret_cast<void***>(actor);
    void* method = table[slot];
    return GameMemory::IsExecutableAddress(method)
        ? reinterpret_cast<std::uintptr_t>(method)
        : 0;
}

SoundAiRuntimeState SoundAiFacade::ReadRuntimeState(
    void* activity) const {
    SoundAiRuntimeState state{};
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi) return state;

    state.primary = soundAi;
    state.activity = activity;
    state.dispatcher = game::Field<void*>(
        soundAi, game::layout::SoundAiDispatch);
    state.leader = game::Field<void*>(
        soundAi, game::layout::SoundAiLeader);
    state.latestCop = game::Field<void*>(
        soundAi, game::layout::SoundAiLatestCop);
    state.pursuit = game::Field<void*>(
        soundAi, game::layout::SoundAiPursuit);
    state.aiPursuit = game::Field<void*>(
        soundAi, game::layout::SoundAiAiPursuit);
    state.strategyFlow = game::Field<void*>(
        soundAi, game::layout::SoundAiStrategyFlow);
    state.roadblockFlow = game::Field<void*>(
        soundAi, game::layout::SoundAiRoadblockFlow);
    state.flags = game::Field<std::uint32_t>(
        soundAi, game::layout::SoundAiFlags);
    state.focus = game::Field<int>(
        soundAi, game::layout::SoundAiFocus);
    state.pursuitState = game::Field<int>(
        soundAi, game::layout::SoundAiPursuitState);
    state.voiceActorCount = VoiceActorCount(activity);

    if (GameMemory::IsReadable(
            state.strategyFlow,
            game::layout::StrategyFlowStage + sizeof(int))) {
        state.strategyStage = game::Field<int>(
            state.strategyFlow,
            game::layout::StrategyFlowStage);
    }
    if (GameMemory::IsReadable(
            state.roadblockFlow,
            game::layout::RoadblockFlowFlags +
                sizeof(std::uint32_t))) {
        state.roadblockFlags = game::Field<std::uint32_t>(
            state.roadblockFlow,
            game::layout::RoadblockFlowFlags);
    }
    state.readable = true;
    return state;
}

bool SoundAiFacade::IsObjectAttached(
    void* activity, void* object) const {
    if (!IsSupportedActivity(activity) ||
        !IsUsableInterface(object)) {
        return false;
    }

    // PlayerCar already exposes the stock Sim::IAttachable. Preserve that
    // identity instead of registering a second sidecar pointer for the same
    // COM owner: native Activity teardown resolves the interface again and
    // requires the returned pointer to match its stored list node exactly.
    void* attachable =
        ResolveObjectAttachable(object);
    if (!GameMemory::IsReadable(
            attachable, sizeof(void*) * 2)) {
        return false;
    }

    void* implementation = *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(activity) +
        kActivityImplementation);
    if (!GameMemory::IsReadable(
            implementation,
            kActivityObjectCount + sizeof(std::uint32_t))) {
        return false;
    }

    void* sentinel = *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(implementation) +
        kActivityObjectList);
    const auto count = *reinterpret_cast<const std::uint32_t*>(
        static_cast<const std::uint8_t*>(implementation) +
        kActivityObjectCount);
    if (!GameMemory::IsReadable(sentinel, sizeof(void*) * 2) ||
        count > static_cast<std::uint32_t>(
                    kMaximumActivityObjects)) {
        return false;
    }

    void* node = *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(sentinel) +
        kActivityNodeNext);
    for (std::uint32_t index = 0;
         index < count && node != sentinel;
         ++index) {
        if (!GameMemory::IsReadable(
                node,
                kActivityNodeAttachable + sizeof(void*))) {
            return false;
        }
        if (*reinterpret_cast<void**>(
                static_cast<std::uint8_t*>(node) +
                kActivityNodeAttachable) == attachable) {
            return true;
        }
        node = *reinterpret_cast<void**>(
            static_cast<std::uint8_t*>(node) +
            kActivityNodeNext);
    }
    return false;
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
    void* activity, std::uint32_t actorId,
    void* expectedActor) const {
    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end)) {
        return false;
    }
    for (auto* pair = begin; pair && pair != end; ++pair) {
        if (pair->unitId == actorId &&
            (!expectedActor ||
             pair->actor == expectedActor) &&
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

SoundAiPursuitStartReportUpdate
SoundAiFacade::DispatchPursuitStartReport(
    void* activity, void* actor,
    void* pursuit) const {
    SoundAiPursuitStartReportUpdate update{};
    update.actor = actor;
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi) return update;

    update.pursuitState = game::Field<int>(
        soundAi, game::layout::SoundAiPursuitState);
    update.focus = game::Field<int>(
        soundAi, game::layout::SoundAiFocus);
    update.voiceActorCount = VoiceActorCount(activity);
    if (update.voiceActorCount <= 0 ||
        !GameMemory::IsReadable(actor, sizeof(void*)) ||
        !pursuit ||
        game::Field<void*>(
            soundAi,
            game::layout::SoundAiPursuit) != pursuit) {
        return update;
    }
    update.actorStateBefore = game::Field<int>(
        actor, game::layout::EaxCopState);
    if (update.pursuitState ==
        game::layout::SoundAiPursuitStateInactive) {
        // The hook runs immediately after native SyncPursuit, before the rest
        // of UpdateStateMachines transitions the new pursuit out of inactive.
        // Wait for the following tick; early speech requests have no active
        // pursuit voice context and are silently discarded.
        return update;
    }

    auto** primarySlot = reinterpret_cast<void**>(
        GameMemory::Rebase(
            game::address::global::SoundAi));
    if (!GameMemory::IsReadable(primarySlot) ||
        *primarySlot != soundAi) {
        return update;
    }

    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end)) {
        return update;
    }
    bool registeredActor = false;
    for (auto* pair = begin; pair && pair != end; ++pair) {
        if (pair->actor == actor) {
            registeredActor = true;
            break;
        }
    }
    if (!registeredActor) return update;

    auto** table = *reinterpret_cast<void***>(actor);
    if (table != reinterpret_cast<void**>(
                     GameMemory::Rebase(
                         game::address::vtable::EaxCop))) {
        return update;
    }

    update.dispatcher = game::Field<void*>(
        soundAi, game::layout::SoundAiDispatch);
    if (!GameMemory::IsReadable(
            update.dispatcher, sizeof(void*)) ||
        *reinterpret_cast<void***>(
            update.dispatcher) !=
            reinterpret_cast<void**>(
                GameMemory::Rebase(
                    game::address::vtable::EaxDispatch))) {
        return update;
    }
    update.dispatcherAvailable = true;

    update.strategyFlow = game::Field<void*>(
        soundAi, game::layout::SoundAiStrategyFlow);
    if (!GameMemory::IsReadable(
            update.strategyFlow,
            game::layout::StrategyFlowStage +
                sizeof(int)) ||
        *reinterpret_cast<void***>(
            update.strategyFlow) !=
            reinterpret_cast<void**>(
                GameMemory::Rebase(
                    game::address::vtable::StrategyFlow)) ||
        !IsSupportedNativeFunction(
            game::address::function::
                SoundAiStrategyFlowUpdate,
            profile::
                kExpectedSoundAiStrategyFlowUpdatePrologue,
            sizeof(
                profile::
                    kExpectedSoundAiStrategyFlowUpdatePrologue))) {
        return update;
    }
    update.strategyStageBefore = game::Field<int>(
        update.strategyFlow,
        game::layout::StrategyFlowStage);
    if (update.strategyStageBefore != 0) {
        // Native StrategyFlow already completed or started the exchange.
        // Treat it as handled so the police-player bridge never replays it.
        update.strategyStageAfter =
            update.strategyStageBefore;
        update.attempted = true;
        update.dispatched = true;
        return update;
    }

    if (!IsSupportedNativeFunction(
            game::address::function::SoundAiMakeLeader,
            profile::kExpectedSoundAiMakeLeaderPrologue,
            sizeof(
                profile::kExpectedSoundAiMakeLeaderPrologue))) {
        return update;
    }
    update.leaderAttempted = true;
    const auto makeLeader =
        reinterpret_cast<MakeLeaderFn>(
            GameMemory::Rebase(
                game::address::function::SoundAiMakeLeader));
    update.leaderAccepted =
        makeLeader(soundAi, actor);
    update.actorStateAfter = game::Field<int>(
        actor, game::layout::EaxCopState);
    if (!update.leaderAccepted ||
        game::Field<void*>(
            soundAi, game::layout::SoundAiLeader) != actor) {
        return update;
    }

    // Run the stock stage-zero strategy as one atomic conversation. It calls
    // EAXCop::ReportPursuitStart, EAXDispatch::Acknowledge and the unit's
    // vehicle-description response, then increments StrategyFlow::mStage.
    // Calling only the first EAXCop virtual leaves mStage at zero and causes
    // the game to replay that report when a later collision sets mInfraction.
    update.attempted = true;
    update.strategyAttempted = true;
    const auto updateStrategyFlow =
        reinterpret_cast<UpdateStrategyFlowFn>(
            GameMemory::Rebase(
                game::address::function::
                    SoundAiStrategyFlowUpdate));
    updateStrategyFlow(update.strategyFlow);
    update.strategyStageAfter = game::Field<int>(
        update.strategyFlow,
        game::layout::StrategyFlowStage);
    update.dispatched =
        update.strategyStageAfter >
        update.strategyStageBefore;
    return update;
}

SoundAiBullhornUpdate SoundAiFacade::DispatchBullhorn(
    void* activity, void* actor,
    void* pursuit) const {
    SoundAiBullhornUpdate update{};
    update.actor = actor;
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi ||
        !GameMemory::IsReadable(actor, sizeof(void*))) {
        return update;
    }

    update.voiceActorCount = VoiceActorCount(activity);
    update.actorState = game::Field<int>(
        actor, game::layout::EaxCopState);
    if (update.voiceActorCount <= 0) return update;

    auto** primarySlot = reinterpret_cast<void**>(
        GameMemory::Rebase(
            game::address::global::SoundAi));
    if (!GameMemory::IsReadable(primarySlot) ||
        *primarySlot != soundAi) {
        return update;
    }

    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end)) {
        return update;
    }
    bool registeredActor = false;
    for (auto* pair = begin; pair && pair != end; ++pair) {
        if (pair->actor == actor) {
            registeredActor = true;
            break;
        }
    }
    if (!registeredActor) return update;

    // Bullhorn speech reads the offender through SoundAI, not through the
    // EAXCop argument. Refuse to speak unless both native observation slots
    // identify the exact pursuit selected by PlayerCar. This prevents a valid
    // voice actor from addressing an old racer after a target switch.
    if (!CAIPursuit(pursuit).IsValid() ||
        game::Field<void*>(
            soundAi,
            game::layout::SoundAiPursuit) != pursuit ||
        game::Field<void*>(
            soundAi,
            game::layout::SoundAiAiPursuit) != pursuit ||
        game::Field<int>(
            soundAi,
            game::layout::SoundAiPursuitState) ==
            game::layout::SoundAiPursuitStateInactive ||
        !IsActivePursuitFocus(
            game::Field<int>(
                soundAi,
                game::layout::SoundAiFocus))) {
        return update;
    }
    update.pursuitContextMatched = true;

    if (game::Field<void*>(
            soundAi,
            game::layout::SoundAiLeader) != actor) {
        if (!IsSupportedNativeFunction(
                game::address::function::SoundAiMakeLeader,
                profile::kExpectedSoundAiMakeLeaderPrologue,
                sizeof(
                    profile::
                        kExpectedSoundAiMakeLeaderPrologue))) {
            return update;
        }
        update.leaderAttempted = true;
        const auto makeLeader =
            reinterpret_cast<MakeLeaderFn>(
                GameMemory::Rebase(
                    game::address::function::
                        SoundAiMakeLeader));
        update.leaderAccepted =
            makeLeader(soundAi, actor);
        update.actorState = game::Field<int>(
            actor, game::layout::EaxCopState);
        if (!update.leaderAccepted ||
            game::Field<void*>(
                soundAi,
                game::layout::SoundAiLeader) != actor) {
            return update;
        }
    } else {
        update.leaderAccepted = true;
    }

    auto** table = *reinterpret_cast<void***>(actor);
    if (table != reinterpret_cast<void**>(
                     GameMemory::Rebase(
                         game::address::vtable::EaxCop)) ||
        !GameMemory::IsReadable(
            table +
                game::slot::EaxCopAttemptVehicleStop,
            sizeof(void*)) ||
        !GameMemory::IsReadable(
            table +
                game::slot::EaxCopSetupBullhorn,
            sizeof(void*))) {
        return update;
    }
    void* setupFunction =
        table[game::slot::EaxCopSetupBullhorn];
    void* virtualFunction =
        table[
            game::slot::EaxCopAttemptVehicleStop];
    if (setupFunction != reinterpret_cast<void*>(
            GameMemory::Rebase(
                game::address::function::
                    EaxCopSetupBullhorn)) ||
        !IsSupportedNativeFunction(
            game::address::function::
                EaxCopSetupBullhorn,
            profile::kExpectedEaxCopSetupBullhornPrologue,
            sizeof(
                profile::
                    kExpectedEaxCopSetupBullhornPrologue)) ||
        virtualFunction != reinterpret_cast<void*>(
            GameMemory::Rebase(
                game::address::function::
                    EaxCopAttemptVehicleStop)) ||
        !IsSupportedNativeFunction(
            game::address::function::
                EaxCopAttemptVehicleStop,
            profile::
                kExpectedEaxCopAttemptVehicleStopPrologue,
            sizeof(
                profile::
                    kExpectedEaxCopAttemptVehicleStopPrologue))) {
        return update;
    }

    update.attempted = true;
    // Stock StrategyFlow first establishes the bullhorn context through
    // Setup_Bullhorn (+0x12C), then submits the real pull-over line through
    // Setup_AttmptVehStp (+0x80). The old +0x204 mapping was CollWorld_Civi
    // and produced a collision report instead of an order to stop.
    reinterpret_cast<SetupBullhornFn>(
        setupFunction)(actor);
    update.setupInvoked = true;
    const auto attemptVehicleStop =
        reinterpret_cast<AttemptVehicleStopFn>(
            virtualFunction);
    attemptVehicleStop(actor);
    update.stopRequestInvoked = true;
    update.invoked = true;
    update.actorState = game::Field<int>(
        actor, game::layout::EaxCopState);
    return update;
}

SoundAiSuspectManeuverUpdate
SoundAiFacade::DispatchSuspectManeuver(
    void* activity, void* actor,
    void* pursuit,
    EPoliceSuspectManeuver maneuver) const {
    SoundAiSuspectManeuverUpdate update{};
    update.actor = actor;
    update.maneuver = maneuver;

    void* soundAi = ResolvePrimary(activity);
    if (!soundAi ||
        !GameMemory::IsReadable(actor, sizeof(void*))) {
        return update;
    }

    update.voiceActorCount = VoiceActorCount(activity);
    if (update.voiceActorCount <= 0) {
        return update;
    }

    auto** primarySlot = reinterpret_cast<void**>(
        GameMemory::Rebase(
            game::address::global::SoundAi));
    if (!GameMemory::IsReadable(primarySlot) ||
        *primarySlot != soundAi) {
        return update;
    }

    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end)) {
        return update;
    }
    bool registeredActor = false;
    for (auto* pair = begin; pair && pair != end; ++pair) {
        if (pair->actor == actor) {
            registeredActor = true;
            break;
        }
    }
    if (!registeredActor) {
        return update;
    }

    update.focus = game::Field<int>(
        soundAi, game::layout::SoundAiFocus);
    if (!CAIPursuit(pursuit).IsValid() ||
        game::Field<void*>(
            soundAi,
            game::layout::SoundAiPursuit) != pursuit ||
        game::Field<void*>(
            soundAi,
            game::layout::SoundAiAiPursuit) != pursuit ||
        game::Field<int>(
            soundAi,
            game::layout::SoundAiPursuitState) ==
            game::layout::SoundAiPursuitStateInactive ||
        !IsActivePursuitFocus(update.focus)) {
        return update;
    }
    update.pursuitContextMatched = true;

    auto** table = *reinterpret_cast<void***>(actor);
    if (table != reinterpret_cast<void**>(
                     GameMemory::Rebase(
                         game::address::vtable::EaxCop))) {
        return update;
    }

    std::size_t slot = 0;
    std::uintptr_t preferredAddress = 0;
    const std::uint8_t* expected = nullptr;
    std::size_t expectedSize = 0;
    switch (maneuver) {
    case EPoliceSuspectManeuver::Brake:
        slot = game::slot::EaxCopReportSuspectBrake;
        preferredAddress =
            game::address::function::
                EaxCopReportSuspectBrake;
        expected =
            profile::
                kExpectedEaxCopReportSuspectBrakePrologue;
        expectedSize = sizeof(
            profile::
                kExpectedEaxCopReportSuspectBrakePrologue);
        break;
    case EPoliceSuspectManeuver::UTurn:
        slot = game::slot::EaxCopReportSuspectUTurn;
        preferredAddress =
            game::address::function::
                EaxCopReportSuspectUTurn;
        expected =
            profile::
                kExpectedEaxCopReportSuspectUTurnPrologue;
        expectedSize = sizeof(
            profile::
                kExpectedEaxCopReportSuspectUTurnPrologue);
        break;
    case EPoliceSuspectManeuver::Behaviour:
        slot =
            game::slot::
                EaxCopReportSuspectBehaviour;
        preferredAddress =
            game::address::function::
                EaxCopReportSuspectBehaviour;
        expected =
            profile::
                kExpectedEaxCopReportSuspectBehaviourPrologue;
        expectedSize = sizeof(
            profile::
                kExpectedEaxCopReportSuspectBehaviourPrologue);
        break;
    }

    if (!GameMemory::IsReadable(
            table + slot, sizeof(void*)) ||
        table[slot] != reinterpret_cast<void*>(
            GameMemory::Rebase(preferredAddress)) ||
        !IsSupportedNativeFunction(
            preferredAddress,
            expected, expectedSize)) {
        return update;
    }

    update.attempted = true;
    // The stock maneuver paths at 0x708155/0x71A29D/0x71A3F1 invoke these
    // EAXCop virtuals without changing SoundAI focus. Forcing focus 5 here
    // diverted the following SoundAI tick away from its active pursuit flow.
    const auto report =
        reinterpret_cast<ReportSuspectManeuverFn>(
            table[slot]);
    report(actor);
    update.invoked = true;
    return update;
}

SoundAiPursuitContextUpdate
SoundAiFacade::PreparePursuitStartContext(
    void* activity) const {
    SoundAiPursuitContextUpdate update{};
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi) return update;

    auto& focus = game::Field<int>(
        soundAi, game::layout::SoundAiFocus);
    auto& flags = game::Field<std::uint32_t>(
        soundAi, game::layout::SoundAiFlags);
    update.previousFocus = focus;
    update.previousFlags = flags;

    // A completed AI-offender pursuit can pass through kTerminal and then
    // kLost before SoundAI finally drops its native pursuit reference. Neither
    // state belongs to the next pursuit. Normalize the one-shot conversation
    // context before its unit is elected leader; normal SoundAI updates remain
    // authoritative after the report has started.
    focus = game::layout::SoundAiFocusPursuit;
    flags &= ~game::layout::SoundAiFlagBusted;

    update.focus = focus;
    update.flags = flags;
    update.prepared = true;
    return update;
}

SoundAiCooldownRecoveryUpdate
SoundAiFacade::RestorePursuitAfterCooldown(
    void* activity, void* pursuit) const {
    SoundAiCooldownRecoveryUpdate update{};
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi || !pursuit) return update;

    update.pursuitReferenced =
        game::Field<void*>(
            soundAi,
            game::layout::SoundAiPursuit) == pursuit ||
        game::Field<void*>(
            soundAi,
            game::layout::SoundAiAiPursuit) == pursuit;
    if (!update.pursuitReferenced) return update;

    auto& focus = game::Field<int>(
        soundAi, game::layout::SoundAiFocus);
    update.previousFocus = focus;
    if (focus == game::layout::SoundAiFocusLost) {
        focus = game::layout::SoundAiFocusPursuit;
        update.restored = true;
    }
    update.focus = focus;
    return update;
}

SoundAiVisualContactUpdate
SoundAiFacade::DispatchRegainVisual(
    void* activity, void* actor,
    void* pursuit) const {
    SoundAiVisualContactUpdate update{};
    update.actor = actor;
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi ||
        !GameMemory::IsReadable(actor, sizeof(void*)) ||
        !CAIPursuit(pursuit).IsValid()) {
        return update;
    }

    update.voiceActorCount = VoiceActorCount(activity);
    update.focus = game::Field<int>(
        soundAi, game::layout::SoundAiFocus);
    if (update.voiceActorCount <= 0) return update;

    auto** primarySlot = reinterpret_cast<void**>(
        GameMemory::Rebase(
            game::address::global::SoundAi));
    if (!GameMemory::IsReadable(primarySlot) ||
        *primarySlot != soundAi) {
        return update;
    }

    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end)) {
        return update;
    }
    bool registeredActor = false;
    for (auto* pair = begin; pair && pair != end; ++pair) {
        if (pair->actor == actor) {
            registeredActor = true;
            break;
        }
    }
    if (!registeredActor) return update;

    // RegainVisual reads the selected offender through SoundAI.  Both native
    // slots must name PlayerCar's pursuit; otherwise a valid voice actor can
    // report one racer while the music strategy follows another.
    if (game::Field<void*>(
            soundAi,
            game::layout::SoundAiPursuit) != pursuit ||
        game::Field<void*>(
            soundAi,
            game::layout::SoundAiAiPursuit) != pursuit ||
        game::Field<int>(
            soundAi,
            game::layout::SoundAiPursuitState) ==
            game::layout::SoundAiPursuitStateInactive ||
        !IsActivePursuitFocus(update.focus)) {
        return update;
    }
    update.pursuitContextMatched = true;

    auto** table = *reinterpret_cast<void***>(actor);
    const std::size_t slot =
        game::slot::EaxCopRegainVisual;
    if (table != reinterpret_cast<void**>(
                     GameMemory::Rebase(
                         game::address::vtable::EaxCop)) ||
        !GameMemory::IsReadable(
            table + slot, sizeof(void*)) ||
        table[slot] != reinterpret_cast<void*>(
            GameMemory::Rebase(
                game::address::function::
                    EaxCopRegainVisual)) ||
        !IsSupportedNativeFunction(
            game::address::function::
                EaxCopRegainVisual,
            profile::kExpectedEaxCopRegainVisualPrologue,
            sizeof(
                profile::
                    kExpectedEaxCopRegainVisualPrologue))) {
        return update;
    }

    update.attempted = true;
    reinterpret_cast<ReportVisualContactFn>(
        table[slot])(actor);
    update.invoked = true;
    return update;
}

SoundAiBustedOutcomeUpdate
SoundAiFacade::DispatchAiPerpBustedOutcome(
    void* activity) const {
    SoundAiBustedOutcomeUpdate update{};
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi) return update;

    update.previousState = game::Field<int>(
        soundAi, game::layout::SoundAiPursuitState);
    update.previousFocus = game::Field<int>(
        soundAi, game::layout::SoundAiFocus);
    update.voiceActorCount = VoiceActorCount(activity);
    if (update.voiceActorCount <= 0 ||
        !IsSupportedNativeFunction(
            game::address::function::
                SoundAiMessageAiPerpBusted,
            profile::
                kExpectedSoundAiMessageAiPerpBustedPrologue,
            sizeof(
                profile::
                    kExpectedSoundAiMessageAiPerpBustedPrologue))) {
        return update;
    }

    update.attempted = true;
    // A short loss of sight can leave SoundAI in kLost even after AIPursuit
    // has reacquired the offender. If the arrest handler runs with that stale
    // focus, the queued "lost" branch wins over the arrest report. Normalize
    // the focus before asking the stock AI-offender handler to report BUSTED.
    if (game::Field<int>(
            soundAi,
            game::layout::SoundAiFocus) ==
        game::layout::SoundAiFocusLost) {
        game::Field<int>(
            soundAi,
            game::layout::SoundAiFocus) =
            game::layout::SoundAiFocusPursuit;
    }
    // SyncPursuit classifies an AI-racer pursuit as non-local and leaves the
    // speech state inactive. Temporarily expose the promoted pursuit as
    // active so the stock AI-offender handler does not discard MPerpBusted.
    game::Field<int>(
        soundAi,
        game::layout::SoundAiPursuitState) =
        game::layout::SoundAiPursuitStateActive;
    const auto messageAiPerpBusted =
        reinterpret_cast<MessageAiPerpBustedFn>(
            GameMemory::Rebase(
                game::address::function::
                    SoundAiMessageAiPerpBusted));
    messageAiPerpBusted(soundAi, nullptr);

    // The promoted AI pursuit occupies the local speech slot only for radio.
    // Mirror the terminal markers used by MessagePerpBusted so the ordinary
    // lost-target state machine cannot enqueue a contradictory outcome.
    game::Field<std::uint32_t>(
        soundAi, game::layout::SoundAiFlags) |=
        game::layout::SoundAiFlagBusted;
    game::Field<int>(
        soundAi, game::layout::SoundAiFocus) =
        game::layout::SoundAiFocusTerminal;
    game::Field<int>(
        soundAi,
        game::layout::SoundAiPursuitState) =
        game::layout::SoundAiPursuitStateInactive;
    update.dispatched = true;
    return update;
}

SoundAiRoadblockUpdate
SoundAiFacade::DispatchRoadblockReport(
    void* activity, void* pursuit) const {
    SoundAiRoadblockUpdate update{};
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi || !CAIPursuit(pursuit).IsValid() ||
        game::Field<void*>(
            soundAi, game::layout::SoundAiPursuit) != pursuit ||
        game::Field<void*>(
            soundAi, game::layout::SoundAiAiPursuit) != pursuit ||
        game::Field<int>(
            soundAi, game::layout::SoundAiPursuitState) ==
            game::layout::SoundAiPursuitStateInactive ||
        !IsActivePursuitFocus(
            game::Field<int>(
                soundAi, game::layout::SoundAiFocus))) {
        return update;
    }
    update.pursuitContextMatched = true;

    update.flow = game::Field<void*>(
        soundAi, game::layout::SoundAiRoadblockFlow);
    if (!GameMemory::IsReadable(
            update.flow,
            game::layout::RoadblockFlowFlags +
                sizeof(std::uint32_t))) {
        return update;
    }
    auto** table = *reinterpret_cast<void***>(update.flow);
    if (table != reinterpret_cast<void**>(
                     GameMemory::Rebase(
                         game::address::vtable::RoadblockFlow)) ||
        !GameMemory::IsReadable(
            table + game::slot::RoadblockFlowUpdate,
            sizeof(void*))) {
        return update;
    }
    void* virtualFunction =
        table[game::slot::RoadblockFlowUpdate];
    if (virtualFunction != reinterpret_cast<void*>(
            GameMemory::Rebase(
                game::address::function::
                    SoundAiRoadblockFlowUpdate)) ||
        !IsSupportedNativeFunction(
            game::address::function::
                SoundAiRoadblockFlowUpdate,
            profile::
                kExpectedSoundAiRoadblockFlowUpdatePrologue,
            sizeof(profile::
                kExpectedSoundAiRoadblockFlowUpdatePrologue))) {
        return update;
    }

    update.flagsBefore = game::Field<std::uint32_t>(
        update.flow, game::layout::RoadblockFlowFlags);
    update.attempted = true;
    using UpdateRoadblockFlowFn =
        void(CPA_THISCALL*)(void*);
    reinterpret_cast<UpdateRoadblockFlowFn>(
        virtualFunction)(update.flow);
    update.flagsAfter = game::Field<std::uint32_t>(
        update.flow, game::layout::RoadblockFlowFlags);
    update.invoked = true;
    return update;
}

bool SoundAiFacade::ReferencesPursuit(
    void* activity, void* pursuit) const {
    if (!pursuit) return false;
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi) return false;

    return game::Field<void*>(
               soundAi,
               game::layout::SoundAiPursuit) == pursuit ||
        game::Field<void*>(
               soundAi,
               game::layout::SoundAiAiPursuit) == pursuit;
}

}  // namespace cpa::nfs
