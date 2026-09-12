#include "nfs/sound_ai.hpp"
#include "nfs/mw05/constants.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/cop_manager.hpp"
#include "nfs/mw05/executable_profile.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/pursuit.hpp"
#include "nfs/vehicle.hpp"
#include "nfs/perpetrator.hpp"

namespace cpa::nfs
{
namespace
{
using ActivityObjectFn = bool(CPA_THISCALL*)(void*, void*);
using GetInterfaceHandleFn = void*(CPA_CDECL*)();
using FindInterfaceFn = void*(CPA_THISCALL*)(void*, void*);
using AddNewCopFn = void(CPA_THISCALL*)(void*, void*);
using RemoveCopFn = void(CPA_THISCALL*)(void*, std::uint32_t);
using MakeLeaderFn = bool(CPA_THISCALL*)(void*, void*);
using SetupBullhornFn = void(CPA_THISCALL*)(void*);
using ReportSuspectManeuverFn = void(CPA_THISCALL*)(void*);
using ReportVisualContactFn = void(CPA_THISCALL*)(void*);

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

void* ResolveObjectAttachable(void* object)
{
    if (!GameMemory::IsReadable(object, game::layout::ComObjectSize))
    {
        return nullptr;
    }
    void* comObject = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(object) + sizeof(void*));
    if (!GameMemory::IsReadable(comObject))
    {
        return nullptr;
    }

    const auto getHandle = reinterpret_cast<GetInterfaceHandleFn>(GameMemory::Rebase(
        game::address::function::GetAttachableInterfaceHandle
    ));
    const auto findInterface = reinterpret_cast<FindInterfaceFn>(GameMemory::Rebase(
        game::address::function::FindInterface
    ));
    return getHandle && findInterface ? findInterface(comObject, getHandle()) : nullptr;
}
} // namespace

void* SoundAiFacade::ResolveActivity(void* copManager) const
{
    void* activity = CAICopManager(copManager).GetSpeechActivity();
    return IsSupportedActivity(activity) ? activity : nullptr;
}

void* SoundAiFacade::ResolvePrimary(void* activity) const
{
    if (!IsSupportedActivity(activity))
    {
        return nullptr;
    }
    auto* primary = static_cast<std::uint8_t*>(activity) - game::layout::SoundAiActivityInterface;
    return IsSupportedPrimary(primary) ? primary : nullptr;
}

bool SoundAiFacade::IsSupportedActivity(void* activity) const
{
    if (!GameMemory::IsReadable(activity))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(activity);
    if (table != reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::SoundAiActivity)) || !
        GameMemory::IsReadable(table + game::slot::ActivityDetach, sizeof(void*)))
    {
        return false;
    }
    return table[game::slot::ActivityAttach] == reinterpret_cast<void*>(
               GameMemory::Rebase(game::address::function::SoundAiActivityAttach)) && table[game::slot::ActivityDetach]
           == reinterpret_cast<void*>(GameMemory::Rebase(game::address::function::SoundAiActivityDetach)) &&
           GameMemory::IsExecutableAddress(table[game::slot::ActivityAttach]) && GameMemory::IsExecutableAddress(
               table[game::slot::ActivityDetach]
           );
}

bool SoundAiFacade::IsSupportedPrimary(void* soundAi) const
{
    if (!GameMemory::IsReadable(soundAi, game::layout::SoundAiObjectSize))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(soundAi);
    if (table != reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::SoundAi)))
    {
        return false;
    }
    auto* activity = static_cast<std::uint8_t*>(soundAi) + game::layout::SoundAiActivityInterface;
    return IsSupportedActivity(activity);
}

bool SoundAiFacade::IsSupportedVoiceActor(void* actor) const
{
    if (!GameMemory::IsReadable(actor, game::layout::EaxCopObjectSize))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(actor);
    return table == reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::EaxCop)) &&
           GameMemory::IsReadable(table, game::slot::EaxCopMethodCount * sizeof(void*));
}

bool SoundAiFacade::SynchronizePlayerContext(
    void* activity,
    void* actor,
    void* pursuit,
    void* playerVehicle,
    bool hasSight
) const
{
    void* soundAi = ResolvePrimary(activity);
    const IPursuitView selected(pursuit);
    if (!soundAi || !selected.IsValid() || !IsSupportedVoiceActor(actor) || game::Field<void*>(
            soundAi,
            game::layout::SoundAiPursuit
        ) != pursuit)
    {
        return false;
    }
    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end))
    {
        return false;
    }
    bool registered = false;
    for (auto* pair = begin; pair && pair != end; ++pair)
    {
        if (pair->actor == actor)
        {
            registered = true;
        }
    }
    if (!registered)
    {
        return false;
    }

    const IVehicleView target = ISimableView(selected.GetTargetSimable()).GetVehicle();
    const IVehicleView player(playerVehicle);
    const IPerpetratorView perp = IPerpetratorView::Find(target);
    if (!target.IsValid() || !player.IsValid() || !perp.IsValid())
    {
        return false;
    }
    const float heat = perp.GetHeat();
    const float speed = target.GetAbsoluteSpeed();
    const Vector3* targetPosition = target.GetPosition();
    const Vector3* playerPosition = player.GetPosition();
    if (!std::isfinite(heat) || heat < 1.0f || heat > game::sound_ai::MaximumHeat || !std::isfinite(speed) || !
        targetPosition || !playerPosition)
    {
        return false;
    }

    // UpdatePerpVehicle (0x71D080) reads LOCAL IPlayer, including the police
    // car's zero Heat. The speech scheduler rejects events outside their Heat
    // range at 0x70CB23. Its bullhorn vehicle predicate also reads +0x168.
    // Rebind the owned Attrib instance with the same collection transaction
    // as 0x71D1A9..0x71D1EE; never memcpy a reference-counted Attrib instance.
    using GetAttributesFn = void*(CPA_THISCALL*)(void*);
    using FindCollectionFn = void*(CPA_CDECL*)(std::uint32_t, std::uint32_t);
    using AssignCollectionFn = void(CPA_THISCALL*)(void*, void*);
    void* simable = target.GetSimable().GetNativeObject();
    auto getAttributes = GameMemory::VirtualFunction<GetAttributesFn>(simable, game::slot::SimableGetAttributes);
    if (!getAttributes || !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(getAttributes)) || !
        IsSupportedNativeFunction(
            game::address::function::AttribFindCollection,
            profile::kExpectedAttribFindCollection,
            sizeof(profile::kExpectedAttribFindCollection)
        ) || !IsSupportedNativeFunction(
            game::address::function::AttribAssignCollection,
            profile::kExpectedAttribAssignCollection,
            sizeof(profile::kExpectedAttribAssignCollection)
        ))
    {
        return false;
    }
    void* attributes = getAttributes(simable);
    if (!GameMemory::IsReadable(attributes, game::layout::AttributeInstanceCollectionExtent))
    {
        return false;
    }
    void* collection = game::Field<void*>(attributes, game::layout::AttributeInstanceCollection);
    if (!GameMemory::IsReadable(collection, game::layout::AttributeCollectionSize))
    {
        return false;
    }
    const auto key = game::Field<std::uint32_t>(collection, game::layout::AttributeCollectionKey);
    void* soundAttributes = static_cast<std::uint8_t*>(soundAi) + game::layout::SoundAiPerpAttributes;
    void* currentCollection = game::Field<void*>(soundAttributes, game::layout::AttributeInstanceCollection);
    if (!GameMemory::IsReadable(currentCollection, game::layout::AttributeCollectionSize) || game::Field<std::uint32_t>(
            currentCollection,
            game::layout::AttributeCollectionKey
        ) != key)
    {
        auto findCollection = reinterpret_cast<FindCollectionFn>(GameMemory::Rebase(
            game::address::function::AttribFindCollection
        ));
        void* replacement = findCollection(game::sound_ai::PerpetratorAttributeClass, key);
        if (!replacement)
        {
            return false;
        }
        reinterpret_cast<AssignCollectionFn>(GameMemory::Rebase(game::address::function::AttribAssignCollection))(
            soundAttributes,
            replacement
        );
    }
    game::Field<int>(soundAi, game::layout::SoundAiHeat) = static_cast<int>(heat);
    game::Field<float>(soundAi, game::layout::SoundAiPerpSpeedMph) =
    speed * game::sound_ai::MilesPerHourPerMeterPerSecond;

    // UpdatePerpVehicle (71D0CB..71D103) resolves this navigation interface,
    // reads its RoadNav at slot 18, then obtains the street speech ID.
    // Use the selected offender rather than LocalPlayer for the same lookup.
    Vector3 heading{};
    game::Field<int>(soundAi, 0x1A4) = 0;
    if (target.ComputeHeading(heading) && std::isfinite(heading.x) && std::isfinite(heading.z))
    {
        game::Field<Vector3>(soundAi, 0x10C) = *targetPosition;
        game::Field<Vector3>(soundAi, 0x124) = heading;
        // Native direction encoding from 7011FF..70126F.
        game::Field<int>(soundAi, 0x1A4) =
        std::fabs(heading.x) > std::fabs(heading.z) ? (heading.x > 0.0f ? 4 : 8) : (heading.z > 0.0f ? 1 : 2);
    }
    game::Field<int>(soundAi, 0x1A8) = 0;
    void* navigation = target.FindInterface(0x00403700u);
    using GetRoadNavFn = void*(CPA_THISCALL*)(void*);
    const auto getRoadNav = GameMemory::VirtualFunction<GetRoadNavFn>(navigation, 18);
    static constexpr std::uint8_t streetBytes[] = {0x66, 0x8B, 0x89, 0x8E, 0, 0, 0};
    if (
    getRoadNav &&
    reinterpret_cast<std::uintptr_t>(getRoadNav) != GameMemory::Rebase(game::address::function::PureCall) &&
    GameMemory::IsExecutableAddress(reinterpret_cast<void*>(getRoadNav)) &&
    IsSupportedNativeFunction(0x00766130u, streetBytes, sizeof(streetBytes)))
    {
        void* nav = getRoadNav(navigation);
        if (GameMemory::IsReadable(nav, 0x90))
        {
            const int street = reinterpret_cast<int(CPA_THISCALL*)(void*)>(GameMemory::Rebase(0x00766130u))(nav);
            if (street > 0 && street < 81)
            {
                game::Field<int>(soundAi, 0x1A8) = street;
            }
        }
    }

    const float dx = targetPosition->x - playerPosition->x;
    const float dy = targetPosition->y - playerPosition->y;
    const float dz = targetPosition->z - playerPosition->z;
    const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (!std::isfinite(distance))
    {
        return false;
    }
    // EAXCop has no AICopCar observation task for PlayerCar. Both the actor
    // selector and scheduler consult these actor flags, not SoundAI +0x148.
    game::Field<float>(actor, game::layout::EaxCopDistance) = distance;
    game::Field<bool>(actor, game::layout::EaxCopActive) = true;
    game::Field<bool>(actor, game::layout::EaxCopHasSight) = hasSight || selected.IsPerpBusted();
    return true;
}

std::uintptr_t SoundAiFacade::GetVoiceMethodAddress(void* actor, std::size_t slot) const
{
    if (slot >= game::slot::EaxCopMethodCount || !IsSupportedVoiceActor(actor))
    {
        return 0;
    }
    auto** table = *reinterpret_cast<void***>(actor);
    void* method = table[slot];
    return GameMemory::IsExecutableAddress(method) ? reinterpret_cast<std::uintptr_t>(method) : 0;
}

SoundAiRuntimeState SoundAiFacade::ReadRuntimeState(void* activity) const
{
    SoundAiRuntimeState state{};
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi)
    {
        return state;
    }

    state.primary = soundAi;
    state.activity = activity;
    state.dispatcher = game::Field<void*>(soundAi, game::layout::SoundAiDispatch);
    state.leader = game::Field<void*>(soundAi, game::layout::SoundAiLeader);
    state.latestCop = game::Field<void*>(soundAi, game::layout::SoundAiLatestCop);
    state.pursuit = game::Field<void*>(soundAi, game::layout::SoundAiPursuit);
    state.aiPursuit = game::Field<void*>(soundAi, game::layout::SoundAiAiPursuit);
    state.strategyFlow = game::Field<void*>(soundAi, game::layout::SoundAiStrategyFlow);
    state.roadblockFlow = game::Field<void*>(soundAi, game::layout::SoundAiRoadblockFlow);
    state.flags = game::Field<std::uint32_t>(soundAi, game::layout::SoundAiFlags);
    state.focus = game::Field<int>(soundAi, game::layout::SoundAiFocus);
    state.pursuitState = game::Field<int>(soundAi, game::layout::SoundAiPursuitState);
    state.voiceActorCount = VoiceActorCount(activity);

    if (GameMemory::IsReadable(state.strategyFlow, game::layout::StrategyFlowStage + sizeof(int)))
    {
        state.strategyStage = game::Field<int>(state.strategyFlow, game::layout::StrategyFlowStage);
    }
    if (GameMemory::IsReadable(state.roadblockFlow, game::layout::RoadblockFlowFlags + sizeof(std::uint32_t)))
    {
        state.roadblockFlags = game::Field<std::uint32_t>(state.roadblockFlow, game::layout::RoadblockFlowFlags);
    }
    state.readable = true;
    return state;
}

bool SoundAiFacade::IsObjectAttached(void* activity, void* object) const
{
    if (!IsSupportedActivity(activity) || !IsUsableInterface(object))
    {
        return false;
    }

    // PlayerCar already exposes the stock Sim::IAttachable. Preserve that
    // identity instead of registering a second sidecar pointer for the same
    // COM owner: native Activity teardown resolves the interface again and
    // requires the returned pointer to match its stored list node exactly.
    void* attachable = ResolveObjectAttachable(object);
    if (!GameMemory::IsReadable(attachable, game::layout::ComObjectSize))
    {
        return false;
    }

    void* implementation = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(activity) + kActivityImplementation);
    if (!GameMemory::IsReadable(implementation, kActivityObjectCount + sizeof(std::uint32_t)))
    {
        return false;
    }

    void* sentinel = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(implementation) + kActivityObjectList);
    const auto count = *reinterpret_cast<const std::uint32_t*>(
        static_cast<const std::uint8_t*>(implementation) + kActivityObjectCount);
    if (!GameMemory::IsReadable(sentinel, game::layout::IntrusiveListLinkSize) || count > static_cast<std::uint32_t>(
            kMaximumActivityObjects))
    {
        return false;
    }

    void* node = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(sentinel) + kActivityNodeNext);
    for (std::uint32_t index = 0; index < count && node != sentinel; ++index)
    {
        if (!GameMemory::IsReadable(node, kActivityNodeAttachable + sizeof(void*)))
        {
            return false;
        }
        if (*reinterpret_cast<void**>(static_cast<std::uint8_t*>(node) + kActivityNodeAttachable) == attachable)
        {
            return true;
        }
        node = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(node) + kActivityNodeNext);
    }
    return false;
}

bool SoundAiFacade::AttachObject(void* activity, void* object) const
{
    if (!IsSupportedActivity(activity) || !IsUsableInterface(object))
    {
        return false;
    }
    const auto attach = GameMemory::VirtualFunction<ActivityObjectFn>(activity, game::slot::ActivityAttach);
    return attach && attach(activity, object);
}

bool SoundAiFacade::DetachObject(void* activity, void* object) const
{
    if (!IsSupportedActivity(activity) || !IsUsableInterface(object))
    {
        return false;
    }
    const auto detach = GameMemory::VirtualFunction<ActivityObjectFn>(activity, game::slot::ActivityDetach);
    return detach && detach(activity, object);
}

int SoundAiFacade::VoiceActorCount(void* activity) const
{
    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end))
    {
        return -1;
    }
    return begin ? end - begin : 0;
}

bool SoundAiFacade::HasVoiceActor(void* activity, std::uint32_t actorId, void* expectedActor) const
{
    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end))
    {
        return false;
    }
    for (auto* pair = begin; pair && pair != end; ++pair)
    {
        if (pair->unitId == actorId && (!expectedActor || pair->actor == expectedActor) && GameMemory::IsReadable(
                pair->actor
            ))
        {
            return true;
        }
    }
    return false;
}

SoundAiVoiceActorUpdate SoundAiFacade::AddPoliceVoiceActor(void* activity, void* vehicle) const
{
    SoundAiVoiceActorUpdate update{};
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi || !IsUsableInterface(vehicle))
    {
        return update;
    }

    VoiceActorPair* beforeBegin = nullptr;
    VoiceActorPair* beforeEnd = nullptr;
    if (!ReadVoiceActors(activity, &beforeBegin, &beforeEnd))
    {
        return update;
    }
    update.actorsBefore = beforeBegin ? beforeEnd - beforeBegin : 0;
    if (!IsSupportedNativeFunction(
        game::address::function::SoundAiAddNewCop,
        profile::kExpectedSoundAiAddNewCopPrologue,
        sizeof(profile::kExpectedSoundAiAddNewCopPrologue)
    ))
    {
        return update;
    }

    std::uint32_t previousIds[kMaximumVoiceActors]{};
    for (int index = 0; index < update.actorsBefore; ++index)
    {
        previousIds[index] = beforeBegin[index].unitId;
    }

    update.attempted = true;
    const auto addNewCop = reinterpret_cast<AddNewCopFn>(GameMemory::Rebase(game::address::function::SoundAiAddNewCop));
    addNewCop(soundAi, vehicle);

    VoiceActorPair* afterBegin = nullptr;
    VoiceActorPair* afterEnd = nullptr;
    if (!ReadVoiceActors(activity, &afterBegin, &afterEnd))
    {
        return update;
    }
    update.actorsAfter = afterBegin ? afterEnd - afterBegin : 0;

    // AddNewCop stores the resulting EAXCop in mLatestCop after inserting
    // {unitId, actor} into its map. Matching the actor pointer gives us the
    // exact ID even if the native call reused an existing entry.
    void* latestActor = game::Field<void*>(soundAi, game::layout::SoundAiLatestCop);
    if (GameMemory::IsReadable(latestActor))
    {
        for (auto* pair = afterBegin; pair && pair != afterEnd; ++pair)
        {
            if (pair->actor == latestActor)
            {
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
    for (auto* pair = afterBegin; pair && pair != afterEnd; ++pair)
    {
        bool existed = false;
        for (int index = 0; index < update.actorsBefore; ++index)
        {
            if (previousIds[index] == pair->unitId)
            {
                existed = true;
                break;
            }
        }
        if (!existed && GameMemory::IsReadable(pair->actor))
        {
            insertedId = pair->unitId;
            insertedActor = pair->actor;
            ++insertedCount;
        }
    }
    if (insertedCount == 1)
    {
        update.succeeded = true;
        update.actorId = insertedId;
        update.actor = insertedActor;
    }
    return update;
}

bool SoundAiFacade::SynchronizeVehicleVoice(
void* activity, void* actor, void* vehicle
) const
{
    const char* name = IVehicleView(vehicle).GetVehicleName();
    void* soundAi = ResolvePrimary(activity);
    if (!name || lstrcmpiA(name, "copcross") != 0 || !soundAi || !IsSupportedVoiceActor(actor))
    {
        return false;
    }
    // SoundAI::GetVoiceID(3), 70DBD7, reserves voice 9 for Cross. EAXCop's
    // constructor stores that ID at +0C (707926); this is not a tactical state.
    auto& voice = game::Field<int>(actor, game::layout::EaxCopState);
    if (voice == 9)
    {
        return true;
    }
    if (HasPendingSpeech(actor))
    {
        return false;
    }
    auto* first = game::Field<int*>(soundAi, 0x6C);
    auto* last = game::Field<int*>(soundAi, 0x70);
    const auto bytes = reinterpret_cast<std::uintptr_t>(last) - reinterpret_cast<std::uintptr_t>(first);
    if (voice <= 0 || !first || bytes > 64u || bytes % sizeof(int) || !GameMemory::IsReadable(first, bytes))
    {
        return false;
    }
    static constexpr std::uint8_t registerBytes[] = {0x53, 0x8B, 0x59, 0x04, 0x85, 0xDB};
    static constexpr std::uint8_t unregisterBytes[] = {0x51, 0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x04};
    void* registry = reinterpret_cast<void*>(GameMemory::Rebase(0x009922C8u));
    if (
    !GameMemory::IsReadable(registry, 8) || !game::Field<void*>(registry, 4) ||
    !IsSupportedNativeFunction(0x00712B70u, registerBytes, sizeof(registerBytes)) ||
    !IsSupportedNativeFunction(0x0070C490u, unregisterBytes, sizeof(unregisterBytes)))
    {
        return false;
    }
    // Exchange with the free voice pool, preserving ownership and capacity.
    // Never take voice 9 from an actor already using it.
    for (auto* item = first; item != last; ++item)
    {
        if (*item == 9)
        {
            using RegisterVoiceFn = void(CPA_THISCALL*)(void*, int);
            reinterpret_cast<RegisterVoiceFn>(GameMemory::Rebase(0x0070C490u))(registry, voice);
            *item = voice;
            voice = 9;
            reinterpret_cast<RegisterVoiceFn>(GameMemory::Rebase(0x00712B70u))(registry, voice);
            return true;
        }
    }
    return false;
}

bool SoundAiFacade::HasPendingSpeech(
void* actor
) const
{
    if (!actor)
    {
        return false;
    }
    // Native queued event vectors (709D90/713BC8), event speaker at +0C.
    for (std::uintptr_t offset = 0; offset < 0x50; offset += 0x14)
    {
        auto* queue = reinterpret_cast<void*>(GameMemory::Rebase(0x00993398u + offset));
        if (!GameMemory::IsReadable(queue, 8))
        {
            return true;
        }
        auto* first = game::Field<void**>(queue, 0);
        auto* last = game::Field<void**>(queue, 4);
        const auto bytes = reinterpret_cast<std::uintptr_t>(last) - reinterpret_cast<std::uintptr_t>(first);
        if (!bytes)
        {
            continue;
        }
        if (bytes > 4096u || bytes % sizeof(void*) || !GameMemory::IsReadable(first, bytes))
        {
            return true;
        }
        for (auto* item = first; item != last; ++item)
        {
            if (GameMemory::IsReadable(*item, 0x10) && game::Field<void*>(*item, 0x0C) == actor)
            {
                return true;
            }
        }
    }
    auto* slot = reinterpret_cast<void**>(GameMemory::Rebase(0x0099225Cu));
    if (GameMemory::IsReadable(slot) && GameMemory::IsReadable(*slot, 0x10) && game::Field<void*>(*slot, 0x0C) == actor)
    {
        return true;
    }
    // Currently playing event: the same owner path cleared by 709DEA.
    auto* runtimeSlot = reinterpret_cast<void**>(GameMemory::Rebase(0x00992230u));
    if (!GameMemory::IsReadable(runtimeSlot) || !GameMemory::IsReadable(*runtimeSlot, 0x8C))
    {
        return false;
    }
    void* playing = game::Field<void*>(*runtimeSlot, 0x88);
    return GameMemory::IsReadable(playing, 0x10) && game::Field<void*>(playing, 0x0C) == actor;
}

bool SoundAiFacade::RemovePoliceVoiceActor(void* activity, std::uint32_t actorId) const
{
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi)
    {
        return false;
    }
    if (!HasVoiceActor(activity, actorId))
    {
        return true;
    }
    if (!IsSupportedNativeFunction(
        game::address::function::SoundAiRemoveCop,
        profile::kExpectedSoundAiRemoveCopPrologue,
        sizeof(profile::kExpectedSoundAiRemoveCopPrologue)
    ))
    {
        return false;
    }
    const auto removeCop = reinterpret_cast<RemoveCopFn>(GameMemory::Rebase(game::address::function::SoundAiRemoveCop));
    removeCop(soundAi, actorId);
    return !HasVoiceActor(activity, actorId);
}

SoundAiPursuitStartReportUpdate SoundAiFacade::DispatchPursuitStartReport(
    void* activity,
    void* actor,
    void* pursuit
) const
{
    SoundAiPursuitStartReportUpdate update{};
    update.actor = actor;
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi)
    {
        return update;
    }

    update.pursuitState = game::Field<int>(soundAi, game::layout::SoundAiPursuitState);
    update.focus = game::Field<int>(soundAi, game::layout::SoundAiFocus);
    update.voiceActorCount = VoiceActorCount(activity);
    if (update.voiceActorCount <= 0 || !IsSupportedVoiceActor(actor) || !pursuit || game::Field<void*>(
            soundAi,
            game::layout::SoundAiPursuit
        ) != pursuit)
    {
        return update;
    }
    update.actorStateBefore = game::Field<int>(actor, game::layout::EaxCopState);
    if (update.pursuitState == game::layout::SoundAiPursuitStateInactive)
    {
        // The hook runs immediately after native SyncPursuit, before the rest
        // of UpdateStateMachines transitions the new pursuit out of inactive.
        // Wait for the following tick; early speech requests have no active
        // pursuit voice context and are silently discarded.
        return update;
    }

    auto** primarySlot = reinterpret_cast<void**>(GameMemory::Rebase(game::address::global::SoundAi));
    if (!GameMemory::IsReadable(primarySlot) || *primarySlot != soundAi)
    {
        return update;
    }

    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end))
    {
        return update;
    }
    bool registeredActor = false;
    for (auto* pair = begin; pair && pair != end; ++pair)
    {
        if (pair->actor == actor)
        {
            registeredActor = true;
            break;
        }
    }
    if (!registeredActor)
    {
        return update;
    }

    auto** table = *reinterpret_cast<void***>(actor);
    if (table != reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::EaxCop)))
    {
        return update;
    }

    update.dispatcher = game::Field<void*>(soundAi, game::layout::SoundAiDispatch);
    if (!GameMemory::IsReadable(update.dispatcher, sizeof(void*)) || *reinterpret_cast<void***>(update.dispatcher) !=
        reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::EaxDispatch)))
    {
        return update;
    }
    update.dispatcherAvailable = true;

    update.setupFlow = game::Field<void*>(soundAi, game::layout::SoundAiSetupFlow);
    if (!GameMemory::IsReadable(update.setupFlow, game::layout::SetupFlowReportingUnit + sizeof(std::int16_t)) || *
        reinterpret_cast<void***>(update.setupFlow) != reinterpret_cast<void**>(
            GameMemory::Rebase(game::address::vtable::SetupFlow)) || !IsSupportedNativeFunction(
            game::address::function::SoundAiSetupFlowUpdate,
            profile::kExpectedSoundAiSetupFlowUpdatePrologue,
            sizeof(profile::kExpectedSoundAiSetupFlowUpdatePrologue)
        ))
    {
        return update;
    }
    update.setupStageBefore = game::Field<int>(update.setupFlow, game::layout::SetupFlowStage);
    const int setupState = game::Field<int>(update.setupFlow, game::layout::SetupFlowState);
    if ((setupState == game::sound_ai::SetupExchangeState && update.setupStageBefore != 0) || setupState ==
        game::sound_ai::SetupTerminalState || setupState == -1)
    {
        // Native SetupFlow already completed or started the exchange.
        // Treat it as handled so the police-player bridge never replays it.
        update.setupStageAfter = update.setupStageBefore;
        update.attempted = true;
        update.dispatched = true;
        return update;
    }
    if (setupState != game::sound_ai::SetupExchangeState || update.focus != game::layout::SoundAiFocusPursuit || (
            update.pursuitState != 0 && update.pursuitState != 1))
    {
        return update;
    }

    if (!IsSupportedNativeFunction(
            game::address::function::SoundAiMakeLeader,
            profile::kExpectedSoundAiMakeLeaderPrologue,
            sizeof(profile::kExpectedSoundAiMakeLeaderPrologue)
        ) || !IsSupportedNativeFunction(
            game::address::function::EaxCopAttemptVehicleStop,
            profile::kExpectedEaxCopAttemptVehicleStopPrologue,
            sizeof(profile::kExpectedEaxCopAttemptVehicleStopPrologue)
        ) || !IsSupportedNativeFunction(
            game::address::function::EaxDispatchAcknowledgePursuit,
            profile::kExpectedEaxDispatchAcknowledgePursuit,
            sizeof(profile::kExpectedEaxDispatchAcknowledgePursuit)
        ))
    {
        return update;
    }
    update.leaderAttempted = true;
    const auto makeLeader = reinterpret_cast<MakeLeaderFn>(GameMemory::Rebase(
        game::address::function::SoundAiMakeLeader
    ));
    update.leaderAccepted = makeLeader(soundAi, actor);
    update.actorStateAfter = game::Field<int>(actor, game::layout::EaxCopState);
    if (!update.leaderAccepted || game::Field<void*>(soundAi, game::layout::SoundAiLeader) != actor)
    {
        return update;
    }

    // Reproduce the short state-2 exchange at 0x719D9B..0x719DE8, using
    // PlayerCar explicitly. The stock nearest-actor selector can choose an
    // AI cop instead, even after MakeLeader accepted the player unit.
    // State (+4) and substage (+0xC) are distinct: merely reaching state 1
    // is not evidence that the initial report was requested.
    update.attempted = true;
    update.setupAttempted = true;
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(GameMemory::Rebase(game::address::function::EaxCopAttemptVehicleStop))(
        actor
    );
    game::Field<std::int16_t>(update.setupFlow, game::layout::SetupFlowReportingUnit) = static_cast<std::int16_t>(
        game::Field<int>(actor, game::layout::EaxCopState));
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(GameMemory::Rebase(
        game::address::function::EaxDispatchAcknowledgePursuit
    ))(update.dispatcher);
    game::Field<int>(update.setupFlow, game::layout::SetupFlowStage) = 1;
    update.setupStageAfter = game::Field<int>(update.setupFlow, game::layout::SetupFlowStage);
    update.dispatched = update.setupStageAfter > update.setupStageBefore || game::Field<int>(
                            update.setupFlow,
                            game::layout::SetupFlowState
                        ) == -1;
    return update;
}

bool SoundAiFacade::DispatchLocationReport(
void* activity, void* actor, void* pursuit
) const
{
    void* soundAi = ResolvePrimary(activity);
    static constexpr std::uint8_t signature[] = {0xA1, 0xC8, 0x3C, 0x99, 0x00, 0x83, 0xEC, 0x20};
    constexpr std::uintptr_t address = 0x00718390u;
    if (
    !soundAi || !IsSupportedVoiceActor(actor) || !IPursuitView(pursuit).IsValid() ||
    game::Field<void*>(soundAi, game::layout::SoundAiPursuit) != pursuit ||
    game::Field<void*>(soundAi, game::layout::SoundAiAiPursuit) != pursuit ||
    !game::Field<bool>(actor, game::layout::EaxCopHasSight) ||
    game::Field<int>(soundAi, game::layout::SoundAiFocus) != game::layout::SoundAiFocusStrategy ||
    game::Field<int>(soundAi, 0x1A8) <= 0 || game::Field<int>(soundAi, 0x1A8) >= 81 ||
    game::Field<int>(soundAi, 0x1A4) <= 0 || GetVoiceMethodAddress(actor, 35) != GameMemory::Rebase(address) ||
    !IsSupportedNativeFunction(address, signature, sizeof(signature)))
    {
        return false;
    }
    // No parameters: native Setup_LocationReport includes street, heading and
    // singular/plural context. The scheduler owns the actual playback queue.
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(GameMemory::Rebase(address))(actor);
    return true;
}

SoundAiBullhornUpdate SoundAiFacade::DispatchBullhorn(void* activity, void* actor, void* pursuit) const
{
    SoundAiBullhornUpdate update{};
    update.actor = actor;
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi || !IsSupportedVoiceActor(actor))
    {
        return update;
    }

    update.voiceActorCount = VoiceActorCount(activity);
    update.actorState = game::Field<int>(actor, game::layout::EaxCopState);
    if (update.voiceActorCount <= 0)
    {
        return update;
    }

    auto** primarySlot = reinterpret_cast<void**>(GameMemory::Rebase(game::address::global::SoundAi));
    if (!GameMemory::IsReadable(primarySlot) || *primarySlot != soundAi)
    {
        return update;
    }

    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end))
    {
        return update;
    }
    bool registeredActor = false;
    for (auto* pair = begin; pair && pair != end; ++pair)
    {
        if (pair->actor == actor)
        {
            registeredActor = true;
            break;
        }
    }
    if (!registeredActor)
    {
        return update;
    }

    // Bullhorn speech reads the offender through SoundAI, not through the
    // EAXCop argument. Refuse to speak unless both native observation slots
    // identify the exact pursuit selected by PlayerCar. This prevents a valid
    // voice actor from addressing an old racer after a target switch.
    if (!IPursuitView(pursuit).IsValid() || game::Field<void*>(soundAi, game::layout::SoundAiPursuit) != pursuit ||
        game::Field<void*>(soundAi, game::layout::SoundAiAiPursuit) != pursuit || game::Field<int>(
            soundAi,
            game::layout::SoundAiPursuitState
        ) == game::layout::SoundAiPursuitStateInactive || !IsActivePursuitFocus(
            game::Field<int>(soundAi, game::layout::SoundAiFocus)
        ))
    {
        return update;
    }
    update.pursuitContextMatched = true;

    if (game::Field<void*>(soundAi, game::layout::SoundAiLeader) != actor)
    {
        if (!IsSupportedNativeFunction(
            game::address::function::SoundAiMakeLeader,
            profile::kExpectedSoundAiMakeLeaderPrologue,
            sizeof(profile::kExpectedSoundAiMakeLeaderPrologue)
        ))
        {
            return update;
        }
        update.leaderAttempted = true;
        const auto makeLeader = reinterpret_cast<MakeLeaderFn>(GameMemory::Rebase(
            game::address::function::SoundAiMakeLeader
        ));
        update.leaderAccepted = makeLeader(soundAi, actor);
        update.actorState = game::Field<int>(actor, game::layout::EaxCopState);
        if (!update.leaderAccepted || game::Field<void*>(soundAi, game::layout::SoundAiLeader) != actor)
        {
            return update;
        }
    }
    else
    {
        update.leaderAccepted = true;
    }

    const auto setupFunction = GetVoiceMethodAddress(actor, game::slot::EaxCopSetupBullhorn);
    if (setupFunction != GameMemory::Rebase(game::address::function::EaxCopSetupBullhorn) || !IsSupportedNativeFunction(
            game::address::function::EaxCopSetupBullhorn,
            profile::kExpectedEaxCopSetupBullhornPrologue,
            sizeof(profile::kExpectedEaxCopSetupBullhornPrologue)
        ))
    {
        return update;
    }
    // Setup_Bullhorn returns void even when its first predicate rejects the
    // current vehicle context. Do not count that no-op as a spoken request.
    static constexpr std::uint8_t eligibleBytes[] = {0x64, 0xA1, 0, 0, 0, 0, 0x6A, 0xFF};
    constexpr std::uintptr_t eligibleAddress = 0x007050D0u;
    if (
    !IsSupportedNativeFunction(eligibleAddress, eligibleBytes, sizeof(eligibleBytes)) ||
    !reinterpret_cast<bool(CPA_CDECL*)()>(GameMemory::Rebase(eligibleAddress))())
    {
        return update;
    }
    update.attempted = true;
    // +0x12C is the dedicated loudspeaker event. +0x80 is the initial
    // pursuit RADIO report and repeating it restarts that exchange.
    reinterpret_cast<SetupBullhornFn>(setupFunction)(actor);
    update.setupInvoked = true;
    update.invoked = true;
    update.actorState = game::Field<int>(actor, game::layout::EaxCopState);
    return update;
}

SoundAiSuspectManeuverUpdate SoundAiFacade::DispatchSuspectManeuver(
    void* activity,
    void* actor,
    void* pursuit,
    EPoliceSuspectManeuver maneuver
) const
{
    SoundAiSuspectManeuverUpdate update{};
    update.actor = actor;
    update.maneuver = maneuver;

    void* soundAi = ResolvePrimary(activity);
    if (!soundAi || !GameMemory::IsReadable(actor, sizeof(void*)))
    {
        return update;
    }

    update.voiceActorCount = VoiceActorCount(activity);
    if (update.voiceActorCount <= 0)
    {
        return update;
    }

    auto** primarySlot = reinterpret_cast<void**>(GameMemory::Rebase(game::address::global::SoundAi));
    if (!GameMemory::IsReadable(primarySlot) || *primarySlot != soundAi)
    {
        return update;
    }

    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end))
    {
        return update;
    }
    bool registeredActor = false;
    for (auto* pair = begin; pair && pair != end; ++pair)
    {
        if (pair->actor == actor)
        {
            registeredActor = true;
            break;
        }
    }
    if (!registeredActor)
    {
        return update;
    }

    update.focus = game::Field<int>(soundAi, game::layout::SoundAiFocus);
    if (!IPursuitView(pursuit).IsValid() || game::Field<void*>(soundAi, game::layout::SoundAiPursuit) != pursuit ||
        game::Field<void*>(soundAi, game::layout::SoundAiAiPursuit) != pursuit || game::Field<int>(
            soundAi,
            game::layout::SoundAiPursuitState
        ) == game::layout::SoundAiPursuitStateInactive || !IsActivePursuitFocus(update.focus))
    {
        return update;
    }
    update.pursuitContextMatched = true;

    auto** table = *reinterpret_cast<void***>(actor);
    if (table != reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::EaxCop)))
    {
        return update;
    }

    std::size_t slot = 0;
    std::uintptr_t preferredAddress = 0;
    const std::uint8_t* expected = nullptr;
    std::size_t expectedSize = 0;
    switch (maneuver)
    {
    case EPoliceSuspectManeuver::Brake:
        slot = game::slot::EaxCopReportSuspectBrake;
        preferredAddress = game::address::function::EaxCopReportSuspectBrake;
        expected = profile::kExpectedEaxCopReportSuspectBrakePrologue;
        expectedSize = sizeof(profile::kExpectedEaxCopReportSuspectBrakePrologue);
        break;
    case EPoliceSuspectManeuver::UTurn:
        slot = game::slot::EaxCopReportSuspectUTurn;
        preferredAddress = game::address::function::EaxCopReportSuspectUTurn;
        expected = profile::kExpectedEaxCopReportSuspectUTurnPrologue;
        expectedSize = sizeof(profile::kExpectedEaxCopReportSuspectUTurnPrologue);
        break;
    case EPoliceSuspectManeuver::Behaviour:
        slot = game::slot::EaxCopReportSuspectBehaviour;
        preferredAddress = game::address::function::EaxCopReportSuspectBehaviour;
        expected = profile::kExpectedEaxCopReportSuspectBehaviourPrologue;
        expectedSize = sizeof(profile::kExpectedEaxCopReportSuspectBehaviourPrologue);
        break;
    }

    if (!GameMemory::IsReadable(table + slot, sizeof(void*)) || table[slot] != reinterpret_cast<void*>(
            GameMemory::Rebase(preferredAddress)) || !IsSupportedNativeFunction(
            preferredAddress,
            expected,
            expectedSize
        ))
    {
        return update;
    }

    update.attempted = true;
    // The stock maneuver paths at 0x708155/0x71A29D/0x71A3F1 invoke these
    // EAXCop virtuals without changing SoundAI focus. Forcing focus 5 here
    // diverted the following SoundAI tick away from its active pursuit flow.
    const auto report = reinterpret_cast<ReportSuspectManeuverFn>(table[slot]);
    report(actor);
    update.invoked = true;
    return update;
}

SoundAiPursuitContextUpdate SoundAiFacade::PreparePursuitStartContext(void* activity, void* pursuit) const
{
    SoundAiPursuitContextUpdate update{};
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi || !IPursuitView(pursuit).IsValid() || game::Field<void*>(soundAi, game::layout::SoundAiPursuit) !=
        pursuit || game::Field<void*>(soundAi, game::layout::SoundAiAiPursuit) != pursuit)
    {
        return update;
    }
    auto** primarySlot = reinterpret_cast<void**>(GameMemory::Rebase(game::address::global::SoundAi));
    if (!GameMemory::IsReadable(primarySlot) || *primarySlot != soundAi)
    {
        return update;
    }

    void* setup = game::Field<void*>(soundAi, game::layout::SoundAiSetupFlow);
    if (!GameMemory::IsReadable(setup, game::layout::SetupFlowSize) || *reinterpret_cast<void***>(setup) !=
        reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::SetupFlow)))
    {
        return update;
    }
    auto** table = *reinterpret_cast<void***>(setup);
    // SetupFlow::Reset and Flow::SetState; reset only for a new pursuit.
    static constexpr std::uint8_t resetBytes[] = {0x56, 0x8B, 0xF1, 0x8B, 0x06};
    static constexpr std::uint8_t stateBytes[] = {
        0x8B,
        0x41,
        0x04,
        0x8B,
        0x54,
        game::layout::AttributeCollectionSize,
        0x04
    };
    if (!GameMemory::IsReadable(table, game::slot::FlowVirtualCount * sizeof(void*)) || table[game::slot::FlowReset] !=
        reinterpret_cast<void*>(GameMemory::Rebase(game::address::function::SetupFlowReset)) || table[
            game::slot::FlowSetState] != reinterpret_cast<void*>(
            GameMemory::Rebase(game::address::function::FlowSetState)) || !IsSupportedNativeFunction(
            game::address::function::SetupFlowReset,
            resetBytes,
            sizeof(resetBytes)
        ) || !IsSupportedNativeFunction(game::address::function::FlowSetState, stateBytes, sizeof(stateBytes)) || !
        IsSupportedNativeFunction(
            game::address::function::ClearPoliceSpeechQueue,
            profile::kExpectedClearPoliceSpeechQueue,
            sizeof(profile::kExpectedClearPoliceSpeechQueue)
        ))
    {
        return update;
    }
    // Clear the old operation's queued events through their native owners,
    // just as the pursuit recovery path does at 0x720A9E. Do this once after
    // rebinding, never during a target switch or every speech retry.
    reinterpret_cast<void(CPA_CDECL*)()>(GameMemory::Rebase(game::address::function::ClearPoliceSpeechQueue))();
    reinterpret_cast<void(CPA_THISCALL*)(void*)>(table[game::slot::FlowReset])(setup);
    // Explicit short vehicle-stop exchange. State 1 chooses a setup type
    // from racer-specific observations; PlayerCar has no such AI task.
    game::Field<int>(setup, game::layout::SetupFlowType) = 1;
    game::Field<std::uint8_t>(setup, game::layout::SetupFlowFlag18) = 0;
    game::Field<std::uint8_t>(setup, game::layout::SetupFlowFlag19) = 0;
    game::Field<std::int16_t>(setup, game::layout::SetupFlowReportingUnit) = 0;
    reinterpret_cast<void(CPA_THISCALL*)(void*, int)>(table[game::slot::FlowSetState])(
        setup,
        game::sound_ai::SetupExchangeState
    );

    auto& focus = game::Field<int>(soundAi, game::layout::SoundAiFocus);
    auto& flags = game::Field<std::uint32_t>(soundAi, game::layout::SoundAiFlags);
    update.previousFocus = focus;
    update.previousFlags = flags;

    // A completed AI-offender pursuit can pass through kTerminal and then
    // kLost before SoundAI finally drops its native pursuit reference. Neither
    // state belongs to the next pursuit. Normalize the one-shot conversation
    // context before its unit is elected leader; normal SoundAI updates remain
    // authoritative after the report has started.
    focus = game::layout::SoundAiFocusPursuit;
    // The outgoing terminal state can still be latched even though both
    // pursuit pointers now name the new offender. Release it in the same
    // transaction so the player's report can precede the next native tick.
    game::Field<int>(soundAi, game::layout::SoundAiPursuitState) = game::layout::SoundAiPursuitStateActive;
    // Native recovery clears 0x1200 at 0x720A83 in addition to the busted
    // marker retained by the police-player outcome bridge.
    flags &= ~(game::layout::SoundAiFlagBusted | game::sound_ai::RecoveryFlags);

    update.focus = focus;
    update.flags = flags;
    update.prepared = true;
    return update;
}

SoundAiCooldownRecoveryUpdate SoundAiFacade::RestorePursuitAfterCooldown(void* activity, void* pursuit) const
{
    SoundAiCooldownRecoveryUpdate update{};
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi || !pursuit)
    {
        return update;
    }

    update.pursuitReferenced = game::Field<void*>(soundAi, game::layout::SoundAiPursuit) == pursuit || game::Field<void
                                   *>(soundAi, game::layout::SoundAiAiPursuit) == pursuit;
    if (!update.pursuitReferenced)
    {
        return update;
    }

    auto& focus = game::Field<int>(soundAi, game::layout::SoundAiFocus);
    update.previousFocus = focus;
    if (focus == game::layout::SoundAiFocusLost)
    {
        focus = game::layout::SoundAiFocusPursuit;
        update.restored = true;
    }
    update.focus = focus;
    return update;
}

SoundAiVisualContactUpdate SoundAiFacade::DispatchRegainVisual(void* activity, void* actor, void* pursuit) const
{
    SoundAiVisualContactUpdate update{};
    update.actor = actor;
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi || !GameMemory::IsReadable(actor, sizeof(void*)) || !IPursuitView(pursuit).IsValid())
    {
        return update;
    }

    update.voiceActorCount = VoiceActorCount(activity);
    update.focus = game::Field<int>(soundAi, game::layout::SoundAiFocus);
    if (update.voiceActorCount <= 0)
    {
        return update;
    }

    auto** primarySlot = reinterpret_cast<void**>(GameMemory::Rebase(game::address::global::SoundAi));
    if (!GameMemory::IsReadable(primarySlot) || *primarySlot != soundAi)
    {
        return update;
    }

    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end))
    {
        return update;
    }
    bool registeredActor = false;
    for (auto* pair = begin; pair && pair != end; ++pair)
    {
        if (pair->actor == actor)
        {
            registeredActor = true;
            break;
        }
    }
    if (!registeredActor)
    {
        return update;
    }

    // RegainVisual reads the selected offender through SoundAI.  Both native
    // slots must name PlayerCar's pursuit; otherwise a valid voice actor can
    // report one racer while the music strategy follows another.
    if (game::Field<void*>(soundAi, game::layout::SoundAiPursuit) != pursuit || game::Field<void
            *>(soundAi, game::layout::SoundAiAiPursuit) != pursuit || game::Field<int>(
            soundAi,
            game::layout::SoundAiPursuitState
        ) == game::layout::SoundAiPursuitStateInactive || !IsActivePursuitFocus(update.focus))
    {
        return update;
    }
    update.pursuitContextMatched = true;

    auto** table = *reinterpret_cast<void***>(actor);
    constexpr std::size_t slot = game::slot::EaxCopRegainVisual;
    if (table != reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::EaxCop)) || !
        GameMemory::IsReadable(table + slot, sizeof(void*)) || table[slot] != reinterpret_cast<void*>(
            GameMemory::Rebase(game::address::function::EaxCopRegainVisual)) || !IsSupportedNativeFunction(
            game::address::function::EaxCopRegainVisual,
            profile::kExpectedEaxCopRegainVisualPrologue,
            sizeof(profile::kExpectedEaxCopRegainVisualPrologue)
        ))
    {
        return update;
    }

    update.attempted = true;
    reinterpret_cast<ReportVisualContactFn>(table[slot])(actor);
    update.invoked = true;
    return update;
}

SoundAiBustedOutcomeUpdate SoundAiFacade::DispatchAiPerpBustedOutcome(void* activity, void* actor) const
{
    SoundAiBustedOutcomeUpdate update{};
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi)
    {
        return update;
    }

    update.previousState = game::Field<int>(soundAi, game::layout::SoundAiPursuitState);
    update.previousFocus = game::Field<int>(soundAi, game::layout::SoundAiFocus);
    update.voiceActorCount = VoiceActorCount(activity);
    // Preserve the result even if the actor is not ready to speak this frame.
    // Otherwise the native lost-target machine can run before our retry.
    game::Field<std::uint32_t>(soundAi, game::layout::SoundAiFlags) |= game::layout::SoundAiFlagBusted;
    game::Field<int>(soundAi, game::layout::SoundAiFocus) = game::layout::SoundAiFocusTerminal;
    game::Field<int>(soundAi, game::layout::SoundAiPursuitState) = game::layout::SoundAiPursuitStateInactive;
    // MessageAiPerpBusted picks an arbitrary native cop and returns void,
    // including when no actor can report. Use the player's registered actor
    // and the exact Arrest_Arrest virtual called by that handler (0x70AD28).
    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end))
    {
        return update;
    }
    bool registered = false;
    for (auto* pair = begin; pair && pair != end; ++pair)
    {
        if (pair->actor == actor)
        {
            registered = true;
        }
    }
    if (!registered || GetVoiceMethodAddress(actor, game::slot::EaxCopReportArrest) !=
        GameMemory::Rebase(game::address::function::EaxCopReportArrest) || !IsSupportedNativeFunction(
            game::address::function::EaxCopReportArrest,
            profile::kExpectedEaxCopReportArrest,
            sizeof(profile::kExpectedEaxCopReportArrest)
        ))
    {
        return update;
    }

    // Wait for the player's current report to finish. A void EAX call is not
    // evidence that the scheduler accepted the event.
    if (HasPendingSpeech(actor))
    {
        return update;
    }
    game::Field<bool>(actor, game::layout::EaxCopActive) = true;
    game::Field<bool>(actor, game::layout::EaxCopHasSight) = true;
    update.attempted = true;
    reinterpret_cast<ReportSuspectManeuverFn>(GameMemory::Rebase(game::address::function::EaxCopReportArrest))(actor);

    update.dispatched = HasPendingSpeech(actor);
    return update;
}

SoundAiRoadblockUpdate SoundAiFacade::DispatchRoadblockReport(void* activity, void* pursuit) const
{
    SoundAiRoadblockUpdate update{};
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi || !IPursuitView(pursuit).IsValid() || game::Field<void*>(soundAi, game::layout::SoundAiPursuit) !=
        pursuit || game::Field<void*>(soundAi, game::layout::SoundAiAiPursuit) != pursuit || game::Field<int>(
            soundAi,
            game::layout::SoundAiPursuitState
        ) == game::layout::SoundAiPursuitStateInactive || !IsActivePursuitFocus(
            game::Field<int>(soundAi, game::layout::SoundAiFocus)
        ))
    {
        return update;
    }
    update.pursuitContextMatched = true;

    update.flow = game::Field<void*>(soundAi, game::layout::SoundAiRoadblockFlow);
    if (!GameMemory::IsReadable(update.flow, game::layout::RoadblockFlowFlags + sizeof(std::uint32_t)))
    {
        return update;
    }
    auto** table = *reinterpret_cast<void***>(update.flow);
    if (table != reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::RoadblockFlow)) || !
        GameMemory::IsReadable(table + game::slot::RoadblockFlowUpdate, sizeof(void*)))
    {
        return update;
    }
    void* virtualFunction = table[game::slot::RoadblockFlowUpdate];
    if (virtualFunction != reinterpret_cast<void*>(
            GameMemory::Rebase(game::address::function::SoundAiRoadblockFlowUpdate)) || !IsSupportedNativeFunction(
            game::address::function::SoundAiRoadblockFlowUpdate,
            profile::kExpectedSoundAiRoadblockFlowUpdatePrologue,
            sizeof(profile::kExpectedSoundAiRoadblockFlowUpdatePrologue)
        ))
    {
        return update;
    }

    update.flagsBefore = game::Field<std::uint32_t>(update.flow, game::layout::RoadblockFlowFlags);
    update.attempted = true;
    using UpdateRoadblockFlowFn = void(CPA_THISCALL*)(void*);
    reinterpret_cast<UpdateRoadblockFlowFn>(virtualFunction)(update.flow);
    update.flagsAfter = game::Field<std::uint32_t>(update.flow, game::layout::RoadblockFlowFlags);
    update.invoked = true;
    return update;
}

bool SoundAiFacade::ReferencesPursuit(void* activity, void* pursuit) const
{
    if (!pursuit)
    {
        return false;
    }
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi)
    {
        return false;
    }

    return game::Field<void*>(soundAi, game::layout::SoundAiPursuit) == pursuit || game::Field<void*>(
               soundAi,
               game::layout::SoundAiAiPursuit
           ) == pursuit;
}

bool SoundAiFacade::IsUsableInterface(void* object)
{
    if (!GameMemory::IsReadable(object, game::layout::ComObjectSize))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(object);
    void* comOwner = *reinterpret_cast<void**>(static_cast<std::uint8_t*>(object) + sizeof(void*));
    return GameMemory::IsReadable(table) && GameMemory::IsExecutableAddress(table[0]) && GameMemory::IsReadable(
               comOwner
           );
}

bool SoundAiFacade::ReadVoiceActors(void* activity, VoiceActorPair** begin, VoiceActorPair** end) const
{
    void* soundAi = ResolvePrimary(activity);
    if (!soundAi)
    {
        return false;
    }

    auto* first = game::Field<VoiceActorPair*>(soundAi, game::layout::SoundAiActorMapBegin);
    auto* last = game::Field<VoiceActorPair*>(soundAi, game::layout::SoundAiActorMapEnd);
    auto* capacity = game::Field<VoiceActorPair*>(soundAi, game::layout::SoundAiActorMapCapacity);
    if (!first && !last && !capacity)
    {
        if (begin)
        {
            *begin = nullptr;
        }
        if (end)
        {
            *end = nullptr;
        }
        return true;
    }
    if (!first || last < first || capacity < last)
    {
        return false;
    }

    const auto count = last - first;
    const auto capacityCount = capacity - first;
    if (count < 0 || count > kMaximumVoiceActors || capacityCount < count || capacityCount > kMaximumVoiceActors)
    {
        return false;
    }
    if (count > 0 && !GameMemory::IsReadable(first, static_cast<std::size_t>(count) * sizeof(VoiceActorPair)))
    {
        return false;
    }
    if (begin)
    {
        *begin = first;
    }
    if (end)
    {
        *end = last;
    }
    return true;
}

bool SoundAiFacade::IsSupportedNativeFunction(
    std::uintptr_t preferredAddress,
    const std::uint8_t* expected,
    std::size_t expectedSize
)
{
    const auto* function = reinterpret_cast<const std::uint8_t*>(GameMemory::Rebase(preferredAddress));
    return expected && expectedSize > 0 && GameMemory::IsExecutableAddress(function) && GameMemory::IsReadable(
               function,
               expectedSize
           ) && std::memcmp(function, expected, expectedSize) == 0;
}

bool SoundAiFacade::IsActivePursuitFocus(int focus)
{
    return focus == game::layout::SoundAiFocusPursuit || focus == game::layout::SoundAiFocusStrategy || focus ==
           game::layout::SoundAiFocusAnytime;
}
} // namespace cpa::nfs
