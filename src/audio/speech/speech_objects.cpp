#include "platform/mw05/types.hpp"
#include "audio/speech/speech_objects.hpp"
#include "audio/speech/voice_registry.hpp"
#include "audio/speech/police_speech_events.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/sound_ai.hpp"
#include "platform/mw05/executable_profile.hpp"
#include "platform/mw05/police_speech.hpp"

namespace cpa::nfs
{
bool SoundAIView::ReadVoiceActors(VoiceActorPair** begin, VoiceActorPair** end) const
{
    native::SoundAI* soundAi = GetNativeObject();
    constexpr int kMaximumVoiceActors = 64;
    if (!soundAi)
    {
        return false;
    }

    auto* first = game::GetField<VoiceActorPair*>(soundAi, game::layout::SoundAiActorMapBegin);
    auto* last = game::GetField<VoiceActorPair*>(soundAi, game::layout::SoundAiActorMapEnd);
    auto* capacity = game::GetField<VoiceActorPair*>(soundAi, game::layout::SoundAiActorMapCapacity);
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

float SoundAIView::GetNearestCopDistance() const
{
    return game::GetField<float>(m_object, game::layout::SoundAiNearestCopDistance);
}

int SoundAIView::GetCopObservationCount() const
{
    return game::GetField<std::uint16_t>(m_object, game::layout::SoundAiCopObservationCount);
}

float SoundAIView::GetSpeedMph() const
{
    return game::GetField<float>(m_object, game::layout::SoundAiPerpSpeedMph);
}

SoundAIView SoundAIView::CreateFromActivity(native::IActivity* activity)
{
    if (!IsSupportedActivity(activity))
    {
        return SoundAIView{};
    }
    auto* primary = reinterpret_cast<std::uint8_t*>(activity) - game::layout::SoundAiActivityInterface;
    return SoundAIView(reinterpret_cast<native::SoundAI*>(primary));
}

bool SoundAIView::IsSupportedActivity(native::IActivity* activity)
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

bool SoundAIView::IsValid() const

{
    if (!GameMemory::IsReadable(m_object, game::layout::SoundAiObjectSize))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(m_object);
    if (table != reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::SoundAi)))
    {
        return false;
    }
    auto* activity = reinterpret_cast<native::IActivity*>(
        reinterpret_cast<std::uint8_t*>(m_object) + game::layout::SoundAiActivityInterface);
    return IsSupportedActivity(activity);
}

native::IActivity* SoundAIView::GetActivity() const
{
    if (!IsValid())
    {
        return nullptr;
    }
    return reinterpret_cast<native::IActivity*>(reinterpret_cast<std::uint8_t*>(m_object) +
                                                game::layout::SoundAiActivityInterface);
}


void SoundAIView::AddCop(native::IVehicle* vehicle) const
{
    using Call = void(CPA_THISCALL*)(void*, void*);
    GameMemory::GetRebasedFunction<Call>(game::address::function::SoundAiAddNewCop)(m_object, vehicle);
}

void SoundAIView::RemoveCop(std::uint32_t actorId) const
{
    using Call = void(CPA_THISCALL*)(void*, std::uint32_t);
    GameMemory::GetRebasedFunction<Call>(game::address::function::SoundAiRemoveCop)(m_object, actorId);
}

bool SoundAIView::MakeLeader(native::EAXCop* actor) const
{
    using Call = bool(CPA_THISCALL*)(void*, void*);
    return GameMemory::GetRebasedFunction<Call>(game::address::function::SoundAiMakeLeader)(m_object, actor);
}

bool SoundAIView::ExchangeFreeVoice(EAXCopView actor, int wantedId) const
{
    if (!IsValid() || !actor.IsValid())
    {
        return false;
    }
    auto* first = game::GetField<int*>(m_object, game::mw05::SoundAI::VoiceBegin);
    auto* last = game::GetField<int*>(m_object, game::mw05::SoundAI::VoiceEnd);
    const auto bytes = reinterpret_cast<std::uintptr_t>(last) - reinterpret_cast<std::uintptr_t>(first);
    if (actor.GetVoiceId() <= 0 || !first || bytes > 64u || bytes % sizeof(int) || !
        GameMemory::IsReadable(first, bytes))
    {
        return false;
    }

    const auto registry = VoiceRegistryView::Get();
    if (!registry.CanExchange())
    {
        return false;
    }
    // Exchange with the free voice pool, preserving ownership and capacity.
    // Only exchange a voice present in the free pool.
    for (auto* item = first; item != last; ++item)
    {
        if (*item == wantedId)
        {
            registry.Unregister(actor.GetVoiceId());
            *item = actor.GetVoiceId();
            actor.SetVoiceId(wantedId);
            registry.Register(actor.GetVoiceId());
            return true;
        }
    }
    return false;
}

native::SpeechDispatcher* SoundAIView::GetDispatcher() const
{
    return game::GetField<native::SpeechDispatcher*>(m_object, game::layout::SoundAiDispatch);
}

native::EAXCop* SoundAIView::GetLeader() const
{
    return game::GetField<native::EAXCop*>(m_object, game::layout::SoundAiLeader);
}

native::EAXCop* SoundAIView::GetLatestCop() const
{
    return game::GetField<native::EAXCop*>(m_object, game::layout::SoundAiLatestCop);
}

native::IPursuit* SoundAIView::GetPursuit() const
{
    return game::GetField<native::IPursuit*>(m_object, game::layout::SoundAiPursuit);
}

native::IPursuit* SoundAIView::GetAiPursuit() const
{
    return game::GetField<native::IPursuit*>(m_object, game::layout::SoundAiAiPursuit);
}

native::StrategyFlow* SoundAIView::GetStrategyFlow() const
{
    return game::GetField<native::StrategyFlow*>(m_object, game::layout::SoundAiStrategyFlow);
}

native::RoadblockFlow* SoundAIView::GetRoadblockFlow() const
{
    return game::GetField<native::RoadblockFlow*>(m_object, game::layout::SoundAiRoadblockFlow);
}

native::SetupFlow* SoundAIView::GetSetupFlow() const
{
    return game::GetField<native::SetupFlow*>(m_object, game::layout::SoundAiSetupFlow);
}

std::uint32_t SoundAIView::GetFlags() const
{
    return game::GetField<std::uint32_t>(m_object, game::layout::SoundAiFlags);
}

int SoundAIView::GetFocus() const
{
    return game::GetField<int>(m_object, game::layout::SoundAiFocus);
}

int SoundAIView::GetPursuitState() const
{
    return game::GetField<int>(m_object, game::layout::SoundAiPursuitState);
}

void SoundAIView::SetPursuit(native::IPursuit* value) const
{
    game::GetField<native::IPursuit*>(m_object, game::layout::SoundAiPursuit) = value;
}

void SoundAIView::SetPursuitState(int value) const
{
    game::GetField<int>(m_object, game::layout::SoundAiPursuitState) = value;
}

void SoundAIView::SetFocus(int value) const
{
    game::GetField<int>(m_object, game::layout::SoundAiFocus) = value;
}

void SoundAIView::SetFlags(std::uint32_t value) const
{
    game::GetField<std::uint32_t>(m_object, game::layout::SoundAiFlags) = value;
}

bool SoundAIView::DescribeVehiclePaint(native::IVehicle* vehicle) const
{
    using SoundAI = game::mw05::SoundAI;
    auto*& description = game::GetField<VehiclePaintDescription*>(m_object, SoundAI::PaintDescription);
    if (!GameMemory::MatchesCode(SoundAI::DescribeVehiclePaint, SoundAI::DescribeVehiclePaintSignature) || !
        GameMemory::MatchesCode(SoundAI::Allocate, SoundAI::AllocateSignature))
    {
        return false;
    }
    if (!description)
    {
        // Use the allocator paired with SoundAI's native cleanup (652B00).
        description = static_cast<VehiclePaintDescription*>(GameMemory::GetRebasedFunction<void*(CPA_CDECL*)(unsigned)>(
            SoundAI::Allocate
        )(sizeof(VehiclePaintDescription)));
    }
    if (!GameMemory::IsReadable(description, sizeof(VehiclePaintDescription)))
    {
        return false;
    }
    description->color = 0;
    description->flags = 0;
    GameMemory::GetRebasedFunction<bool(CPA_THISCALL*)(void*, native::IVehicle*, VehiclePaintDescription*)>(
        SoundAI::DescribeVehiclePaint
    )(m_object, vehicle, description);

    return true;
}

void SoundAIView::SetHeat(int value) const
{
    game::GetField<int>(m_object, game::layout::SoundAiHeat) = value;
}

void SoundAIView::SetSpeedMph(float value) const
{
    game::GetField<float>(m_object, game::layout::SoundAiPerpSpeedMph) = value;
}

void SoundAIView::SetPosition(const Vector3& value) const
{
    game::GetField<Vector3>(m_object, game::mw05::SoundAI::Position) = value;
}

void SoundAIView::SetHeading(const Vector3& value) const
{
    game::GetField<Vector3>(m_object, game::mw05::SoundAI::Heading) = value;
}

void SoundAIView::SetDirection(int value) const
{
    game::GetField<int>(m_object, game::mw05::SoundAI::Direction) = value;
}

void SoundAIView::SetStreet(int value) const
{
    game::GetField<int>(m_object, game::mw05::SoundAI::Street) = value;
}

int SoundAIView::GetDirection() const
{
    return game::GetField<int>(m_object, game::mw05::SoundAI::Direction);
}

int SoundAIView::GetStreet() const
{
    return game::GetField<int>(m_object, game::mw05::SoundAI::Street);
}

VehiclePaintDescription* SoundAIView::GetPaintDescription() const
{
    return game::GetField<VehiclePaintDescription*>(m_object, game::mw05::SoundAI::PaintDescription);
}

void* SoundAIView::GetModelAttributes() const
{
    return game::GetField<void*>(m_object, game::mw05::SoundAI::ModelAttributes);
}

bool EAXCopView::IsValid() const
{
    if (!GameMemory::IsReadable(m_object, game::layout::EaxCopObjectSize))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(m_object);
    return table == reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::EaxCop)) &&
           GameMemory::IsReadable(table, game::slot::EaxCopMethodCount * sizeof(void*));
}

std::uintptr_t EAXCopView::GetMethodAddress(std::size_t slot) const
{
    if (!IsValid() || slot >= game::slot::EaxCopMethodCount)
    {
        return 0u;
    }
    auto** table = *reinterpret_cast<void***>(m_object);
    return GameMemory::IsExecutableAddress(table[slot]) ? reinterpret_cast<std::uintptr_t>(table[slot]) : 0u;
}

bool EAXCopView::SetupBullhorn() const
{
    const auto function = GetMethodAddress(game::slot::EaxCopSetupBullhorn);
    if (function != GameMemory::Rebase(game::address::function::EaxCopSetupBullhorn) || !GameMemory::MatchesCode(
            game::address::function::EaxCopSetupBullhorn,
            profile::kExpectedEaxCopSetupBullhornPrologue
        ))
    {
        return false;
    }
    using Setup = void(CPA_THISCALL*)(void*);
    reinterpret_cast<Setup>(function)(m_object);
    return true;
}

bool EAXCopView::SupportsReport(const PoliceSpeechSpec& report) const
{
    return IsValid() && report.arguments <= 2 && GameMemory::MatchesBytes(
               reinterpret_cast<void*>(GameMemory::Rebase(report.method)),
               report.signature.data(),
               report.signature.size()
           );
}

bool EAXCopView::Report(const PoliceSpeechSpec& report, std::uint32_t argument, std::uint32_t secondArgument) const
{
    if (!SupportsReport(report))
    {
        return false;
    }
    if (report.arguments == 0)
    {
        GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(void*)>(report.method)(m_object);
    }
    else if (report.arguments == 1)
    {
        GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(void*, std::uint32_t)>(report.method)(m_object, argument);
    }
    else
    {
        GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(void*, std::uint32_t, std::uint32_t)>(report.method)(
            m_object,
            argument,
            secondArgument
        );
    }
    return true;
}

bool EAXCopView::ReportSpikeStripDeployment() const
{
    using Profile = game::mw05::PoliceSpeech;
    // Same actor ID and selector used by EAXCop::RBApproach. Do not fabricate
    // a native roadblock or report TireBlow/RBEngage when merely placing a belt.
    if (!IsValid() || !GameMemory::IsReadable(m_object, Profile::ActorIdOffset + sizeof(std::uint32_t))
        || !GameMemory::MatchesCode(Profile::SubmitAddress, Profile::SubmitSignature)) return false;
    const std::uint32_t parameters[] = {game::GetField<std::uint32_t>(m_object, Profile::ActorIdOffset), 2};
    Profile::Submit(sizeof(parameters), parameters,
        reinterpret_cast<void*>(GameMemory::Rebase(Profile::ApproachDescriptor)),
        reinterpret_cast<void*>(GameMemory::Rebase(Profile::ApproachState)), m_object);
    return true;
}

bool EAXCopView::ReportLocation() const
{
    using Profile = game::mw05::SoundAI;
    if (GetMethodAddress(Profile::ReportLocationSlot) != GameMemory::Rebase(Profile::ReportLocation) || !
        GameMemory::MatchesCode(Profile::ReportLocation, Profile::ReportLocationSignature))
    {
        return false;
    }
    GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(void*)>(Profile::ReportLocation)(m_object);
    return true;
}

bool EAXCopView::ReportManeuver(EPoliceSuspectManeuver maneuver) const
{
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

    if (!preferredAddress || GetMethodAddress(slot) != GameMemory::Rebase(preferredAddress) || !GameMemory::MatchesCode(
            preferredAddress,
            expected,
            expectedSize
        ))
    {
        return false;
    }
    GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(void*)>(preferredAddress)(m_object);
    return true;
}

bool EAXCopView::RegainVisual() const
{
    if (GetMethodAddress(game::slot::EaxCopRegainVisual) !=
        GameMemory::Rebase(game::address::function::EaxCopRegainVisual) || !GameMemory::MatchesCode(
            game::address::function::EaxCopRegainVisual,
            profile::kExpectedEaxCopRegainVisualPrologue
        ))
    {
        return false;
    }
    GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(void*)>(game::address::function::EaxCopRegainVisual)(m_object);
    return true;
}

bool EAXCopView::CanReportArrest() const
{
    return GetMethodAddress(game::slot::EaxCopReportArrest) == GameMemory::Rebase(
               game::address::function::EaxCopReportArrest
           ) && GameMemory::MatchesCode(
               game::address::function::EaxCopReportArrest,
               profile::kExpectedEaxCopReportArrest
           );
}

void EAXCopView::ReportArrest() const
{
    GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(void*)>(game::address::function::EaxCopReportArrest)(m_object);
}

bool EAXCopView::ExecuteStrategy() const
{
    using Profile = game::mw05::SoundAI;
    if (GetMethodAddress(Profile::ExecuteStrategySlot) != GameMemory::Rebase(Profile::ExecuteStrategy) || !
        GameMemory::MatchesCode(Profile::ExecuteStrategy, Profile::ExecuteStrategySignature))
    {
        return false;
    }
    GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(void*)>(Profile::ExecuteStrategy)(m_object);
    return true;
}

bool EAXCopView::AnnounceStrategy(int formation) const
{
    using Profile = game::mw05::SoundAI;
    if (GetMethodAddress(Profile::AnnounceStrategySlot) != GameMemory::Rebase(Profile::AnnounceStrategy) || !
        GameMemory::MatchesCode(Profile::AnnounceStrategy, Profile::AnnounceStrategySignature))
    {
        return false;
    }
    GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(void*, int)>(Profile::AnnounceStrategy)(m_object, formation);
    return true;
}

void EAXCopView::AttemptVehicleStop() const
{
    using Call = void(CPA_THISCALL*)(void*);
    GameMemory::GetRebasedFunction<Call>(game::address::function::EaxCopAttemptVehicleStop)(m_object);
}

int EAXCopView::GetVoiceId() const
{
    return game::GetField<int>(m_object, game::layout::EaxCopState);
}

void EAXCopView::SetVoiceId(int state) const
{
    game::GetField<int>(m_object, game::layout::EaxCopState) = state;
}

void EAXCopView::SetObservation(float distance, bool hasSight) const
{
    game::GetField<float>(m_object, game::layout::EaxCopDistance) = distance;
    game::GetField<bool>(m_object, game::layout::EaxCopActive) = true;
    game::GetField<bool>(m_object, game::layout::EaxCopHasSight) = hasSight;
}

bool EAXCopView::HasSight() const
{
    return game::GetField<bool>(m_object, game::layout::EaxCopHasSight);
}

void EAXCopView::SetSight(bool visible) const
{
    game::GetField<bool>(m_object, game::layout::EaxCopHasSight) = visible;
}

void EAXCopView::SetActive(bool active) const
{
    game::GetField<bool>(m_object, game::layout::EaxCopActive) = active;
}
} // namespace cpa::nfs
