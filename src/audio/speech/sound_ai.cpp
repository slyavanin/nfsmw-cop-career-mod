#include "platform/mw05/types.hpp"
#include "vehicle/vehicle_navigation.hpp"
#include "world/sim_activity.hpp"
#include "audio/speech/sound_ai.hpp"
#include "audio/speech/speech_objects.hpp"
#include "audio/speech/speech_queue.hpp"
#include "audio/speech/setup_flow.hpp"
#include "audio/speech/roadblock_flow.hpp"
#include "resource/attributes/attributes.hpp"
#include "platform/mw05/sound_ai.hpp"
#include "platform/mw05/constants.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "pursuit/cop_manager.hpp"
#include "platform/mw05/executable_profile.hpp"
#include "platform/mw05/native.hpp"
#include "pursuit/pursuit.hpp"
#include "vehicle/vehicle.hpp"
#include "pursuit/perpetrator.hpp"

namespace cpa::nfs
{
using SoundAI = game::mw05::SoundAI;


native::IActivity* SoundAiFacade::ResolveActivity(native::AICopManager* copManager) const
{
    native::IActivity* activity = CAICopManager(copManager).GetSpeechActivity();
    return IsSupportedActivity(activity) ? activity : nullptr;
}

native::IActivity* SoundAiFacade::ResolveActivityFromPrimary(native::SoundAI* soundAi) const
{
    return SoundAIView(soundAi).GetActivity();
}

native::SoundAI* SoundAiFacade::ResolvePrimary(native::IActivity* activity) const
{
    return SoundAIView::FromActivity(activity).GetNativeObject();
}

bool SoundAiFacade::IsSupportedActivity(native::IActivity* activity) const
{
    return SoundAIView::IsSupportedActivity(activity);
}

bool SoundAiFacade::IsSupportedPrimary(native::SoundAI* soundAi) const
{
    return SoundAIView(soundAi).IsValid();
}

bool SoundAiFacade::IsSupportedVoiceActor(native::EAXCop* actor) const
{
    return EAXCopView(actor).IsValid();
}

bool SoundAiFacade::SynchronizePlayerContext(
    native::IActivity* activity,
    native::EAXCop* actor,
    native::IPursuit* pursuit,
    native::IVehicle* playerVehicle,
    bool hasSight
) const
{
    native::SoundAI* soundAi = ResolvePrimary(activity);
    const IPursuitView selected(pursuit);
    if (!soundAi || !selected.IsValid() || !IsSupportedVoiceActor(actor) || SoundAIView(soundAi).GetPursuit() !=
        pursuit)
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
    native::ISimable* simable = target.GetSimable().GetNativeObject();
    auto getAttributes = GameMemory::VirtualFunction<GetAttributesFn>(simable, game::slot::SimableGetAttributes);
    if (!getAttributes || !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(getAttributes)) || !
        GameMemory::MatchesCode(game::address::function::AttribFindCollection, profile::kExpectedAttribFindCollection)
        || !GameMemory::MatchesCode(
            game::address::function::AttribAssignCollection,
            profile::kExpectedAttribAssignCollection
        ))
    {
        return false;
    }
    const auto collection = AttributeInstanceView(
        reinterpret_cast<native::AttributeInstance*>(getAttributes(simable))
    ).GetCollection();
    if (!collection.IsValid())
    {
        return false;
    }
    const auto key = collection.GetKey();
    const AttributeInstanceView soundAttributes(
        reinterpret_cast<native::AttributeInstance*>(
            reinterpret_cast<std::uint8_t*>(soundAi) + game::layout::SoundAiPerpAttributes)
    );
    const auto current = soundAttributes.GetCollection();
    if (!current.IsValid() || current.GetKey() != key)
    {
        if (!soundAttributes.AssignCollection(
            AttributeCollectionView::Find(game::sound_ai::PerpetratorAttributeClass, key)
        ))
        {
            return false;
        }
    }
    // Native UpdatePerpVehicle caches LocalPlayer's paint at +230h. Refresh
    // that native-owned 8-byte record from the selected IVehicle instead.
    // 7012E0 is thiscall(soundAI, IVehicle*, record*), ret 8; it maps the
    // actual FE paint part to the game's speech colour and appearance flags.

    if (!SoundAIView(soundAi).DescribeVehiclePaint(target.GetNativeObject()))
    {
        return false;
    }

    SoundAIView(soundAi).SetHeat(static_cast<int>(heat));
    SoundAIView(soundAi).SetSpeedMph(speed * game::sound_ai::MilesPerHourPerMeterPerSecond);

    // UpdatePerpVehicle (71D0CB..71D103) resolves this navigation interface,
    // reads its RoadNav at slot 18, then obtains the street speech ID.
    // Use the selected offender rather than LocalPlayer for the same lookup.
    Vector3 heading{};
    SoundAIView(soundAi).SetDirection(0);
    if (target.ComputeHeading(heading) && std::isfinite(heading.x) && std::isfinite(heading.z))
    {
        SoundAIView(soundAi).SetPosition(*targetPosition);
        SoundAIView(soundAi).SetHeading(heading);
        // Native direction encoding from 7011FF..70126F.
        SoundAIView(soundAi).SetDirection(
            std::fabs(heading.x) > std::fabs(heading.z) ? (heading.x > 0.0f ? 4 : 8) : (heading.z > 0.0f ? 1 : 2)
        );
    }
    SoundAIView(soundAi).SetStreet(0);
    int street = 0;
    if (VehicleNavigationView::Find(target).GetRoadNavigation().ReadStreetSpeechId(street))
    {
        SoundAIView(soundAi).SetStreet(street);
    }


    const float distance = std::sqrt(DistanceSquared(*targetPosition, *playerPosition));
    if (!std::isfinite(distance))
    {
        return false;
    }
    // EAXCop has no AICopCar observation task for PlayerCar. Both the actor
    // selector and scheduler consult these actor flags, not SoundAI +0x148.
    EAXCopView(actor).SetObservation(distance, hasSight || selected.IsPerpBusted());
    return true;
}

std::uintptr_t SoundAiFacade::GetVoiceMethodAddress(native::EAXCop* actor, std::size_t slot) const
{
    return EAXCopView(actor).GetMethodAddress(slot);
}

SoundAiRuntimeState SoundAiFacade::ReadRuntimeState(native::IActivity* activity) const
{
    SoundAiRuntimeState state{};
    native::SoundAI* soundAi = ResolvePrimary(activity);
    if (!soundAi)
    {
        return state;
    }

    state.primary = soundAi;
    state.activity = activity;
    state.dispatcher = SoundAIView(soundAi).GetDispatcher();
    state.leader = SoundAIView(soundAi).GetLeader();
    state.latestCop = SoundAIView(soundAi).GetLatestCop();
    state.pursuit = SoundAIView(soundAi).GetPursuit();
    state.aiPursuit = SoundAIView(soundAi).GetAiPursuit();
    state.strategyFlow = SoundAIView(soundAi).GetStrategyFlow();
    state.roadblockFlow = SoundAIView(soundAi).GetRoadblockFlow();
    state.flags = SoundAIView(soundAi).GetFlags();
    state.focus = SoundAIView(soundAi).GetFocus();
    state.pursuitState = SoundAIView(soundAi).GetPursuitState();
    state.voiceActorCount = VoiceActorCount(activity);

    StrategyFlowView(state.strategyFlow).ReadStage(state.strategyStage);
    const RoadblockFlowView roadblock(state.roadblockFlow);
    if (roadblock.IsReadable())
    {
        state.roadblockFlags = roadblock.GetFlags();
    }
    state.readable = true;
    return state;
}

bool SoundAiFacade::IsObjectAttached(native::IActivity* activity, native::SimInterface* object) const
{
    return IsSupportedActivity(activity) && SimActivityView(activity).Contains(AttachableView::Resolve(object));
}

bool SoundAiFacade::AttachObject(native::IActivity* activity, native::SimInterface* object) const
{
    return IsSupportedActivity(activity) && SimActivityView(activity).Attach(object);
}

bool SoundAiFacade::DetachObject(native::IActivity* activity, native::SimInterface* object) const
{
    return IsSupportedActivity(activity) && SimActivityView(activity).Detach(object);
}

int SoundAiFacade::VoiceActorCount(native::IActivity* activity) const
{
    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end))
    {
        return -1;
    }
    return begin ? end - begin : 0;
}

bool SoundAiFacade::HasVoiceActor(
    native::IActivity* activity,
    std::uint32_t actorId,
    native::EAXCop* expectedActor
) const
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

SoundAiVoiceActorUpdate SoundAiFacade::AddPoliceVoiceActor(native::IActivity* activity, native::IVehicle* vehicle) const
{
    SoundAiVoiceActorUpdate update{};
    native::SoundAI* soundAi = ResolvePrimary(activity);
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
    if (!GameMemory::MatchesCode(game::address::function::SoundAiAddNewCop, profile::kExpectedSoundAiAddNewCopPrologue))
    {
        return update;
    }

    // 71FAC1..71FAD6: AddNewCop keys the actor map by the vehicle's
    // ISimable::GetOwnerHandle (slot 13), not by mLatestCop. AddNewCop can
    // return without creating an actor and leave mLatestCop unchanged.
    const auto simable = IVehicleView(vehicle).GetSimable().GetNativeObject();
    using GetOwnerHandleFn = std::uint32_t(CPA_THISCALL*)(native::ISimable*);
    const auto getOwnerHandle = GameMemory::VirtualFunction<GetOwnerHandleFn>(simable, game::slot::SimableOwnerHandle);
    if (!getOwnerHandle || !GameMemory::IsExecutableAddress(reinterpret_cast<void*>(getOwnerHandle)))
    {
        return update;
    }
    const auto expectedId = getOwnerHandle(simable);
    if (!expectedId)
    {
        return update;
    }

    update.attempted = true;
    SoundAIView(soundAi).AddCop(vehicle);

    VoiceActorPair* afterBegin = nullptr;
    VoiceActorPair* afterEnd = nullptr;
    if (!ReadVoiceActors(activity, &afterBegin, &afterEnd))
    {
        return update;
    }
    update.actorsAfter = afterBegin ? afterEnd - afterBegin : 0;

    for (auto* pair = afterBegin; pair && pair != afterEnd; ++pair)
    {
        if (pair->unitId == expectedId && IsSupportedVoiceActor(pair->actor))
        {
            update.succeeded = true;
            update.actorId = pair->unitId;
            update.actor = pair->actor;
            break;
        }
    }
    return update;
}

bool SoundAiFacade::SynchronizeVehicleVoice(
    native::IActivity* activity,
    native::EAXCop* actor,
    native::IVehicle* vehicle
) const
{
    const char* name = IVehicleView(vehicle).GetVehicleName();
    native::SoundAI* soundAi = ResolvePrimary(activity);
    if (!name || lstrcmpiA(name, "copcross") != 0 || !soundAi || !IsSupportedVoiceActor(actor))
    {
        return false;
    }
    // SoundAI::GetVoiceID(3), 70DBD7, reserves voice 9 for Cross. EAXCop's
    // constructor stores that ID at +0C (707926); this is not a tactical state.

    if (EAXCopView(actor).GetVoiceId() == 9)
    {
        return true;
    }
    if (HasPendingSpeech(actor))
    {
        return false;
    }
    return SoundAIView(soundAi).ExchangeFreeVoice(EAXCopView(actor), 9);
}

bool SoundAiFacade::HasLostVisualReport(native::EAXCop* actor) const
{
    return HasPendingSpeech(actor, SoundAI::LostVisualEvent);
}

bool SoundAiFacade::HasPendingSpeech(native::EAXCop* actor, std::uintptr_t eventDescriptor) const
{
    if (!actor)
    {
        return false;
    }
    const auto queued = SpeechQueueView::FindQueued(actor, eventDescriptor);
    if (queued == SpeechSearchResult::Found)
    {
        return true;
    }
    if (queued == SpeechSearchResult::Unreadable)
    {
        return eventDescriptor == 0;
    }
    return SpeechEventView::Pending().Matches(actor, eventDescriptor) || SpeechEventView::Playing().Matches(
               actor,
               eventDescriptor
           );
}

bool SoundAiFacade::RemovePoliceVoiceActor(native::IActivity* activity, std::uint32_t actorId) const
{
    native::SoundAI* soundAi = ResolvePrimary(activity);
    if (!soundAi)
    {
        return false;
    }
    if (!HasVoiceActor(activity, actorId))
    {
        return true;
    }
    if (!GameMemory::MatchesCode(game::address::function::SoundAiRemoveCop, profile::kExpectedSoundAiRemoveCopPrologue))
    {
        return false;
    }
    SoundAIView(soundAi).RemoveCop(actorId);
    return !HasVoiceActor(activity, actorId);
}

SoundAiPursuitStartReportUpdate SoundAiFacade::DispatchPursuitStartReport(
    native::IActivity* activity,
    native::EAXCop* actor,
    native::IPursuit* pursuit
) const
{
    SoundAiPursuitStartReportUpdate update{};
    update.actor = actor;
    native::SoundAI* soundAi = ResolvePrimary(activity);
    if (!soundAi)
    {
        return update;
    }

    update.pursuitState = SoundAIView(soundAi).GetPursuitState();
    update.focus = SoundAIView(soundAi).GetFocus();
    update.voiceActorCount = VoiceActorCount(activity);
    if (update.voiceActorCount <= 0 || !IsSupportedVoiceActor(actor) || !pursuit || SoundAIView(soundAi).GetPursuit() !=
        pursuit)
    {
        return update;
    }
    update.actorStateBefore = EAXCopView(actor).GetVoiceId();
    if (update.pursuitState == game::layout::SoundAiPursuitStateInactive)
    {
        // The hook runs immediately after native SyncPursuit, before the rest
        // of UpdateStateMachines transitions the new pursuit out of inactive.
        // Wait for the following tick; early speech requests have no active
        // pursuit voice context and are silently discarded.
        return update;
    }

    if (!IsCurrentPrimary(soundAi) || !ContainsVoiceActor(activity, actor))
    {
        return update;
    }

    auto** table = *reinterpret_cast<void***>(actor);
    if (table != reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::EaxCop)))
    {
        return update;
    }

    update.dispatcher = SoundAIView(soundAi).GetDispatcher();
    const EAXDispatchView dispatcher(update.dispatcher);
    if (!dispatcher.IsValid())
    {
        return update;
    }
    update.dispatcherAvailable = true;

    update.setupFlow = SoundAIView(soundAi).GetSetupFlow();
    const SetupFlowView setup(update.setupFlow);
    if (!setup.IsValid())
    {
        return update;
    }
    update.setupStageBefore = setup.GetStage();
    const int setupState = setup.GetState();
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

    if (!GameMemory::MatchesCode(
            game::address::function::SoundAiMakeLeader,
            profile::kExpectedSoundAiMakeLeaderPrologue
        ) || !GameMemory::MatchesCode(
            game::address::function::EaxCopAttemptVehicleStop,
            profile::kExpectedEaxCopAttemptVehicleStopPrologue
        ) || !GameMemory::MatchesCode(
            game::address::function::EaxDispatchAcknowledgePursuit,
            profile::kExpectedEaxDispatchAcknowledgePursuit
        ))
    {
        return update;
    }
    update.leaderAttempted = true;
    update.leaderAccepted = SoundAIView(soundAi).MakeLeader(actor);
    update.actorStateAfter = EAXCopView(actor).GetVoiceId();
    if (!update.leaderAccepted || SoundAIView(soundAi).GetLeader() != actor)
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
    EAXCopView(actor).AttemptVehicleStop();
    setup.SetReportingUnit(static_cast<std::int16_t>(EAXCopView(actor).GetVoiceId()));
    dispatcher.AcknowledgePursuit();
    setup.SetStage(1);
    update.setupStageAfter = setup.GetStage();
    update.dispatched = update.setupStageAfter > update.setupStageBefore || setup.GetState() == -1;
    return update;
}

bool SoundAiFacade::DispatchPoliceTactic(
    native::IActivity* activity,
    native::EAXCop* actor,
    native::IPursuit* pursuit,
    bool executing
) const
{
    native::SoundAI* soundAi = ResolvePrimary(activity);
    const IPursuitView selected(pursuit);
    if (!soundAi || !IsCurrentPrimary(soundAi) || !IsSupportedVoiceActor(actor) || !ContainsVoiceActor(activity, actor)
        || !selected.IsValid() || selected.IsPerpBusted() || selected.IsInCooldown() || selected.GetNumCops() <= 0 ||
        SoundAIView(soundAi).GetPursuit() != pursuit || SoundAIView(soundAi).GetAiPursuit() != pursuit || !
        EAXCopView(actor).HasSight() || SoundAIView(soundAi).GetFocus() != game::layout::SoundAiFocusStrategy ||
        HasPendingSpeech(actor))
    {
        return false;
    }
    const auto formation = selected.GetFormationType();
    if (formation != PursuitFormation::Pit && formation != PursuitFormation::Box && formation !=
        PursuitFormation::RollingBlock && formation != PursuitFormation::Herd)
    {
        return false;
    }
    if (executing)
    {
        if (!selected.IsCollapseActive() || !EAXCopView(actor).ExecuteStrategy())
        {
            return false;
        }
    }
    else if (!EAXCopView(actor).AnnounceStrategy(static_cast<int>(formation)))
    {
        return false;
    }
    return HasPendingSpeech(actor);
}

SpeechDelivery SoundAiFacade::DispatchPoliceReport(
    native::IActivity* activity,
    native::EAXCop* actor,
    native::IPursuit* pursuit,
    PoliceSpeechEvent event,
    std::uint32_t argument,
    std::uint32_t secondArgument
) const
{
    if (event >= PoliceSpeechEvent::Count)
    {
        return SpeechDelivery::Unsupported;
    }
    const auto& report = GetPoliceSpeechSpec(event);
    native::SoundAI* soundAi = ResolvePrimary(activity);
    const IPursuitView selected(pursuit);
    if (!soundAi || !IsCurrentPrimary(soundAi) || !IsSupportedVoiceActor(actor) || !ContainsVoiceActor(activity, actor)
        || !selected.IsValid() || selected.IsPerpBusted() || SoundAIView(soundAi).GetPursuit() != pursuit ||
        SoundAIView(soundAi).GetAiPursuit() != pursuit)
    {
        return SpeechDelivery::ContextNotReady;
    }
    if (HasPoliceReport(actor, event))
    {
        // The actor survives A -> B -> A. A descriptor alone cannot identify
        // which target an older vehicle report describes. Wait for that exact
        // event to drain, then submit a fresh report with this target's data.
        return event == PoliceSpeechEvent::VehicleDescription ? SpeechDelivery::QueueBusy : SpeechDelivery::Accepted;
    }
    if (!EAXCopView(actor).SupportsReport(report))
    {
        return SpeechDelivery::Unsupported;
    }
    if (selected.IsInCooldown() && report.priority != 0)
    {
        return SpeechDelivery::ContextNotReady;
    }
    if (report.priority >= 3 && !EAXCopView(actor).HasSight())
    {
        return SpeechDelivery::ContextNotReady;
    }
    if (event == PoliceSpeechEvent::VehicleDescription)
    {
        if (!EAXCopView(actor).HasSight())
        {
            return SpeechDelivery::ContextNotReady;
        }
        const auto* description = SoundAIView(soundAi).GetPaintDescription();
        void* attributes = SoundAIView(soundAi).GetModelAttributes();
        if (!GameMemory::IsReadable(description, 8) || !GameMemory::IsReadable(attributes, 0x44))
        {
            return SpeechDelivery::ContextNotReady;
        }

        if (!GameMemory::MatchesCode(SoundAI::CanDescribeModel, SoundAI::CanDescribeModelSignature))
        {
            return SpeechDelivery::Unsupported;
        }
        // The same native model predicate used at 71818E. Do not substitute
        // an unrelated car name when this vehicle has no speech attributes.
        if (!game::Field<std::uint32_t>(description, SoundAI::DescriptionColor) || !GameMemory::RebasedFunction<bool(
                CPA_CDECL*)()>(SoundAI::CanDescribeModel)())
        {
            return SpeechDelivery::MissingSpeechData;
        }
    }
    else if (report.priority > 0 && HasPendingSpeech(actor))
    {
        return SpeechDelivery::QueueBusy;
    }
    if (!EAXCopView(actor).Report(report, argument, secondArgument))
    {
        return SpeechDelivery::Unsupported;
    }
    return HasPoliceReport(actor, event) ? SpeechDelivery::Accepted : SpeechDelivery::NativeRejected;
}

bool SoundAiFacade::HasPoliceReport(native::EAXCop* actor, PoliceSpeechEvent event) const
{
    return HasPendingSpeech(actor, GetPoliceSpeechSpec(event).descriptor) || (
               event == PoliceSpeechEvent::InitialBackup && HasPendingSpeech(actor, SoundAI::InitialBackupAlternate));
}

bool SoundAiFacade::DispatchLocationReport(
    native::IActivity* activity,
    native::EAXCop* actor,
    native::IPursuit* pursuit
) const
{
    native::SoundAI* soundAi = ResolvePrimary(activity);

    constexpr std::uintptr_t address = SoundAI::ReportLocation;
    if (!soundAi || !IsSupportedVoiceActor(actor) || !IPursuitView(pursuit).IsValid() || SoundAIView(soundAi).
        GetPursuit() != pursuit || SoundAIView(soundAi).GetAiPursuit() != pursuit || !EAXCopView(actor).HasSight() ||
        SoundAIView(soundAi).GetFocus() != game::layout::SoundAiFocusStrategy || SoundAIView(soundAi).GetStreet() <= 0
        || SoundAIView(soundAi).GetStreet() >= static_cast<int>(SoundAI::FirstInvalidStreet) || SoundAIView(soundAi).
        GetDirection() <= 0 || GetVoiceMethodAddress(actor, SoundAI::ReportLocationSlot) != GameMemory::Rebase(address)
        || !GameMemory::MatchesCode(address, SoundAI::ReportLocationSignature))
    {
        return false;
    }
    // No parameters: native Setup_LocationReport includes street, heading and
    // singular/plural context. The scheduler owns the actual playback queue.
    return EAXCopView(actor).ReportLocation();
}

SoundAiBullhornUpdate SoundAiFacade::DispatchBullhorn(
    native::IActivity* activity,
    native::EAXCop* actor,
    native::IPursuit* pursuit
) const
{
    SoundAiBullhornUpdate update{};
    update.actor = actor;
    native::SoundAI* soundAi = ResolvePrimary(activity);
    if (!soundAi || !IsSupportedVoiceActor(actor))
    {
        return update;
    }

    update.voiceActorCount = VoiceActorCount(activity);
    update.actorState = EAXCopView(actor).GetVoiceId();
    if (update.voiceActorCount <= 0)
    {
        return update;
    }

    if (!IsCurrentPrimary(soundAi) || !ContainsVoiceActor(activity, actor))
    {
        return update;
    }

    // Bullhorn speech reads the offender through SoundAI, not through the
    // EAXCop argument. Refuse to speak unless both native observation slots
    // identify the exact pursuit selected by PlayerCar. This prevents a valid
    // voice actor from addressing an old racer after a target switch.
    if (!IPursuitView(pursuit).IsValid() || !HasActivePursuitContext(soundAi, pursuit, SoundAIView(soundAi).GetFocus()))
    {
        return update;
    }
    update.pursuitContextMatched = true;

    if (SoundAIView(soundAi).GetLeader() != actor)
    {
        if (!GameMemory::MatchesCode(
            game::address::function::SoundAiMakeLeader,
            profile::kExpectedSoundAiMakeLeaderPrologue
        ))
        {
            return update;
        }
        update.leaderAttempted = true;
        update.leaderAccepted = SoundAIView(soundAi).MakeLeader(actor);
        update.actorState = EAXCopView(actor).GetVoiceId();
        if (!update.leaderAccepted || SoundAIView(soundAi).GetLeader() != actor)
        {
            return update;
        }
    }
    else
    {
        update.leaderAccepted = true;
    }

    const auto setupFunction = GetVoiceMethodAddress(actor, game::slot::EaxCopSetupBullhorn);
    if (setupFunction != GameMemory::Rebase(game::address::function::EaxCopSetupBullhorn) || !GameMemory::MatchesCode(
            game::address::function::EaxCopSetupBullhorn,
            profile::kExpectedEaxCopSetupBullhornPrologue
        ))
    {
        return update;
    }
    // Setup_Bullhorn returns void even when its first predicate rejects the
    // current vehicle context. Do not count that no-op as a spoken request.

    constexpr std::uintptr_t eligibleAddress = SoundAI::CanDescribeModel;
    if (!GameMemory::MatchesCode(eligibleAddress, SoundAI::CanDescribeModelEligibilitySignature) || !reinterpret_cast<
            bool(CPA_CDECL*)()>(GameMemory::Rebase(eligibleAddress))())
    {
        return update;
    }
    update.attempted = true;
    // +0x12C is the dedicated loudspeaker event. +0x80 is the initial
    // pursuit RADIO report and repeating it restarts that exchange.
    if (!EAXCopView(actor).SetupBullhorn())
    {
        return update;
    }
    update.setupInvoked = true;
    update.invoked = true;
    update.actorState = EAXCopView(actor).GetVoiceId();
    return update;
}

SoundAiSuspectManeuverUpdate SoundAiFacade::DispatchSuspectManeuver(
    native::IActivity* activity,
    native::EAXCop* actor,
    native::IPursuit* pursuit,
    EPoliceSuspectManeuver maneuver
) const
{
    SoundAiSuspectManeuverUpdate update{};
    update.actor = actor;
    update.maneuver = maneuver;

    native::SoundAI* soundAi = ResolvePrimary(activity);
    if (!soundAi || !GameMemory::IsReadable(actor, sizeof(void*)))
    {
        return update;
    }

    update.voiceActorCount = VoiceActorCount(activity);
    if (update.voiceActorCount <= 0)
    {
        return update;
    }

    if (!IsCurrentPrimary(soundAi) || !ContainsVoiceActor(activity, actor))
    {
        return update;
    }

    update.focus = SoundAIView(soundAi).GetFocus();
    if (!IPursuitView(pursuit).IsValid() || !HasActivePursuitContext(soundAi, pursuit, update.focus))
    {
        return update;
    }
    update.pursuitContextMatched = true;

    update.invoked = EAXCopView(actor).ReportManeuver(maneuver);
    update.attempted = update.invoked;
    return update;
}

SoundAiPursuitContextUpdate SoundAiFacade::PreparePursuitStartContext(
    native::IActivity* activity,
    native::IPursuit* pursuit
) const
{
    SoundAiPursuitContextUpdate update{};
    native::SoundAI* soundAi = ResolvePrimary(activity);
    if (!soundAi || !IPursuitView(pursuit).IsValid() || SoundAIView(soundAi).GetPursuit() != pursuit || SoundAIView(
            soundAi
        ).GetAiPursuit() != pursuit)
    {
        return update;
    }
    if (!IsCurrentPrimary(soundAi))
    {
        return update;
    }

    const SetupFlowView setup(SoundAIView(soundAi).GetSetupFlow());
    if (!setup.CanReset() || !SpeechQueueView::CanClearPoliceQueues())
    {
        return update;
    }
    // Clear old events before resetting the native flow, once per new pursuit.
    SpeechQueueView::ClearPoliceQueues();
    setup.Reset();
    setup.SetType(1);
    setup.ClearExchangeFlags();
    setup.SetReportingUnit(0);
    setup.SetState(game::sound_ai::SetupExchangeState);

    update.previousFocus = SoundAIView(soundAi).GetFocus();
    update.previousFlags = SoundAIView(soundAi).GetFlags();

    // A completed AI-offender pursuit can pass through kTerminal and then
    // kLost before SoundAI finally drops its native pursuit reference. Neither
    // state belongs to the next pursuit. Normalize the one-shot conversation
    // context before its unit is elected leader; normal SoundAI updates remain
    // authoritative after the report has started.
    SoundAIView(soundAi).SetFocus(game::layout::SoundAiFocusPursuit);
    // The outgoing terminal state can still be latched even though both
    // pursuit pointers now name the new offender. Release it in the same
    // transaction so the player's report can precede the next native tick.
    SoundAIView(soundAi).SetPursuitState(game::layout::SoundAiPursuitStateActive);
    // Native recovery clears 0x1200 at 0x720A83 in addition to the busted
    // marker retained by the police-player outcome bridge.
    SoundAIView(soundAi).SetFlags(
        SoundAIView(soundAi).GetFlags() & (~(game::layout::SoundAiFlagBusted | game::sound_ai::RecoveryFlags))
    );

    update.focus = SoundAIView(soundAi).GetFocus();
    update.flags = SoundAIView(soundAi).GetFlags();
    update.prepared = true;
    return update;
}

SoundAiCooldownRecoveryUpdate SoundAiFacade::RestorePursuitAfterCooldown(
    native::IActivity* activity,
    native::IPursuit* pursuit
) const
{
    SoundAiCooldownRecoveryUpdate update{};
    native::SoundAI* soundAi = ResolvePrimary(activity);
    if (!soundAi || !pursuit)
    {
        return update;
    }

    update.pursuitReferenced = SoundAIView(soundAi).GetPursuit() == pursuit || SoundAIView(soundAi).GetAiPursuit() ==
                               pursuit;
    if (!update.pursuitReferenced)
    {
        return update;
    }

    update.previousFocus = SoundAIView(soundAi).GetFocus();
    if (SoundAIView(soundAi).GetFocus() == game::layout::SoundAiFocusLost)
    {
        SoundAIView(soundAi).SetFocus(game::layout::SoundAiFocusPursuit);
        update.restored = true;
    }
    update.focus = SoundAIView(soundAi).GetFocus();
    return update;
}

SoundAiVisualContactUpdate SoundAiFacade::DispatchRegainVisual(
    native::IActivity* activity,
    native::EAXCop* actor,
    native::IPursuit* pursuit
) const
{
    SoundAiVisualContactUpdate update{};
    update.actor = actor;
    native::SoundAI* soundAi = ResolvePrimary(activity);
    if (!soundAi || !GameMemory::IsReadable(actor, sizeof(void*)) || !IPursuitView(pursuit).IsValid())
    {
        return update;
    }

    update.voiceActorCount = VoiceActorCount(activity);
    update.focus = SoundAIView(soundAi).GetFocus();
    if (update.voiceActorCount <= 0)
    {
        return update;
    }

    if (!IsCurrentPrimary(soundAi) || !ContainsVoiceActor(activity, actor))
    {
        return update;
    }

    // RegainVisual reads the selected offender through SoundAI.  Both native
    // slots must name PlayerCar's pursuit; otherwise a valid voice actor can
    // report one racer while the music strategy follows another.
    if (!HasActivePursuitContext(soundAi, pursuit, update.focus))
    {
        return update;
    }
    update.pursuitContextMatched = true;

    update.invoked = EAXCopView(actor).RegainVisual();
    update.attempted = update.invoked;
    return update;
}

SoundAiBustedOutcomeUpdate SoundAiFacade::DispatchAiPerpBustedOutcome(
    native::IActivity* activity,
    native::EAXCop* actor
) const
{
    SoundAiBustedOutcomeUpdate update{};
    update.inspected = true;
    native::SoundAI* soundAi = ResolvePrimary(activity);
    if (!soundAi)
    {
        return update;
    }

    update.previousState = SoundAIView(soundAi).GetPursuitState();
    update.previousFocus = SoundAIView(soundAi).GetFocus();
    update.voiceActorCount = VoiceActorCount(activity);
    // Preserve the result even if the actor is not ready to speak this frame.
    // Otherwise the native lost-target machine can run before our retry.
    SoundAIView(soundAi).SetFlags(SoundAIView(soundAi).GetFlags() | game::layout::SoundAiFlagBusted);
    SoundAIView(soundAi).SetFocus(game::layout::SoundAiFocusTerminal);
    SoundAIView(soundAi).SetPursuitState(game::layout::SoundAiPursuitStateInactive);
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
    update.actorRegistered = registered;
    update.methodSupported = EAXCopView(actor).CanReportArrest();
    if (!update.actorRegistered || !update.methodSupported)
    {
        return update;
    }

    constexpr std::uintptr_t arrestEvent = SoundAI::ArrestEvent;
    if (HasPendingSpeech(actor, arrestEvent))
    {
        update.dispatched = true;
        return update;
    }
    // Queue the terminal report even if an observation is queued/playing.
    // BUSTED suspends the normal actor flows; waiting for all their events
    // can exhaust the outcome deadline without ever requesting Arrest_Arrest.
    // Native 713B20 owns priority and duplicate handling; do not flush other
    // actors' speech or use a lost-suspect/bullhorn event as a substitute.
    EAXCopView(actor).SetActive(true);
    EAXCopView(actor).SetSight(true);
    update.attempted = true;
    EAXCopView(actor).ReportArrest();

    update.dispatched = HasPendingSpeech(actor, arrestEvent);
    return update;
}

SoundAiRoadblockUpdate SoundAiFacade::DispatchRoadblockReport(
    native::IActivity* activity,
    native::IPursuit* pursuit
) const
{
    SoundAiRoadblockUpdate update{};
    native::SoundAI* soundAi = ResolvePrimary(activity);
    if (!soundAi || !IPursuitView(pursuit).IsValid() || !HasActivePursuitContext(
            soundAi,
            pursuit,
            SoundAIView(soundAi).GetFocus()
        ))
    {
        return update;
    }
    update.pursuitContextMatched = true;

    update.flow = SoundAIView(soundAi).GetRoadblockFlow();
    const RoadblockFlowView flow(update.flow);
    if (!flow.CanUpdate())
    {
        return update;
    }
    update.flagsBefore = flow.GetFlags();
    update.attempted = true;
    flow.Update();
    update.flagsAfter = flow.GetFlags();
    update.invoked = true;
    return update;
}

bool SoundAiFacade::ReferencesPursuit(native::IActivity* activity, native::IPursuit* pursuit) const
{
    if (!pursuit)
    {
        return false;
    }
    native::SoundAI* soundAi = ResolvePrimary(activity);
    if (!soundAi)
    {
        return false;
    }

    return SoundAIView(soundAi).GetPursuit() == pursuit || SoundAIView(soundAi).GetAiPursuit() == pursuit;
}

bool SoundAiFacade::IsUsableInterface(native::IVehicle* object)
{
    return AttachableView::IsUsableObject(reinterpret_cast<native::SimInterface*>(object));
}

bool SoundAiFacade::ReadVoiceActors(native::IActivity* activity, VoiceActorPair** begin, VoiceActorPair** end) const
{
    return SoundAIView::FromActivity(activity).ReadVoiceActors(begin, end);
}

bool SoundAiFacade::IsCurrentPrimary(const native::SoundAI* soundAi)
{
    auto** slot = reinterpret_cast<void**>(GameMemory::Rebase(game::address::global::SoundAi));
    return GameMemory::IsReadable(slot) && *slot == soundAi;
}

bool SoundAiFacade::ContainsVoiceActor(native::IActivity* activity, const native::EAXCop* actor) const
{
    VoiceActorPair* begin = nullptr;
    VoiceActorPair* end = nullptr;
    if (!ReadVoiceActors(activity, &begin, &end))
    {
        return false;
    }
    for (auto* pair = begin; pair && pair != end; ++pair)
    {
        if (pair->actor == actor)
        {
            return true;
        }
    }
    return false;
}

bool SoundAiFacade::HasActivePursuitContext(native::SoundAI* soundAi, native::IPursuit* pursuit, int focus)
{
    // Callers have validated the primary object and the requested pursuit.
    // Both native references must agree before speech can address the offender.
    return SoundAIView(soundAi).GetPursuit() == pursuit && game::Field<native::IPursuit
               *>(soundAi, game::layout::SoundAiAiPursuit) == pursuit && SoundAIView(soundAi).GetPursuitState() !=
           game::layout::SoundAiPursuitStateInactive && IsActivePursuitFocus(focus);
}

bool SoundAiFacade::IsActivePursuitFocus(int focus)
{
    return focus == game::layout::SoundAiFocusPursuit || focus == game::layout::SoundAiFocusStrategy || focus ==
           game::layout::SoundAiFocusAnytime;
}
} // namespace cpa::nfs
