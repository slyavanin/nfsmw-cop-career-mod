#include "platform/sdk.hpp"
#include "audio/speech/speech_objects.hpp"
#include "audio/speech/voice_registry.hpp"
#include "audio/speech/police_speech_events.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Abi/SoundAI.h>
#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>
#include <NFSMODSDK/Game.MW05/Abi/PoliceSpeech.h>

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

    auto* first = mw05::GetField<VoiceActorPair*>(soundAi, mw05::layout::SoundAiActorMapBegin);
    auto* last = mw05::GetField<VoiceActorPair*>(soundAi, mw05::layout::SoundAiActorMapEnd);
    auto* capacity = mw05::GetField<VoiceActorPair*>(soundAi, mw05::layout::SoundAiActorMapCapacity);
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
    return mw05::GetField<float>(m_object, mw05::layout::SoundAiNearestCopDistance);
}

int SoundAIView::GetCopObservationCount() const
{
    return mw05::GetField<std::uint16_t>(m_object, mw05::layout::SoundAiCopObservationCount);
}

float SoundAIView::GetSpeedMph() const
{
    return mw05::GetField<float>(m_object, mw05::layout::SoundAiPerpSpeedMph);
}

SoundAIView SoundAIView::CreateFromActivity(native::IActivity* activity)
{
    if (!IsSupportedActivity(activity))
    {
        return SoundAIView{};
    }
    auto* primary = reinterpret_cast<std::uint8_t*>(activity) - mw05::layout::SoundAiActivityInterface;
    return SoundAIView(reinterpret_cast<native::SoundAI*>(primary));
}

bool SoundAIView::IsSupportedActivity(native::IActivity* activity)
{
    if (!GameMemory::IsReadable(activity))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(activity);
    if (table != reinterpret_cast<void**>(GameMemory::Rebase(mw05::address::vtable::SoundAiActivity)) || !
        GameMemory::IsReadable(table + mw05::slot::ActivityDetach, sizeof(void*)))
    {
        return false;
    }
    return table[mw05::slot::ActivityAttach] == reinterpret_cast<void*>(
               GameMemory::Rebase(mw05::address::function::SoundAiActivityAttach)) && table[mw05::slot::ActivityDetach]
           == reinterpret_cast<void*>(GameMemory::Rebase(mw05::address::function::SoundAiActivityDetach)) &&
           GameMemory::IsExecutableAddress(table[mw05::slot::ActivityAttach]) && GameMemory::IsExecutableAddress(
               table[mw05::slot::ActivityDetach]
           );
}

bool SoundAIView::IsValid() const

{
    if (!GameMemory::IsReadable(m_object, mw05::layout::SoundAiObjectSize))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(m_object);
    if (table != reinterpret_cast<void**>(GameMemory::Rebase(mw05::address::vtable::SoundAi)))
    {
        return false;
    }
    auto* activity = reinterpret_cast<native::IActivity*>(
        reinterpret_cast<std::uint8_t*>(m_object) + mw05::layout::SoundAiActivityInterface);
    return IsSupportedActivity(activity);
}

native::IActivity* SoundAIView::GetActivity() const
{
    if (!IsValid())
    {
        return nullptr;
    }
    return reinterpret_cast<native::IActivity*>(reinterpret_cast<std::uint8_t*>(m_object) +
                                                mw05::layout::SoundAiActivityInterface);
}


void SoundAIView::AddCop(native::IVehicle* vehicle) const
{
    using Call = void(NFSMOD_THISCALL*)(void*, void*);
    GameMemory::GetRebasedFunction<Call>(mw05::address::function::SoundAiAddNewCop)(m_object, vehicle);
}

void SoundAIView::RemoveCop(std::uint32_t actorId) const
{
    using Call = void(NFSMOD_THISCALL*)(void*, std::uint32_t);
    GameMemory::GetRebasedFunction<Call>(mw05::address::function::SoundAiRemoveCop)(m_object, actorId);
}

bool SoundAIView::MakeLeader(native::EAXCop* actor) const
{
    using Call = bool(NFSMOD_THISCALL*)(void*, void*);
    return GameMemory::GetRebasedFunction<Call>(mw05::address::function::SoundAiMakeLeader)(m_object, actor);
}

bool SoundAIView::ExchangeFreeVoice(EAXCopView actor, int wantedId) const
{
    if (!IsValid() || !actor.IsValid())
    {
        return false;
    }
    auto* first = mw05::GetField<int*>(m_object, mw05::abi::SoundAI::VoiceBegin);
    auto* last = mw05::GetField<int*>(m_object, mw05::abi::SoundAI::VoiceEnd);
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
    return mw05::GetField<native::SpeechDispatcher*>(m_object, mw05::layout::SoundAiDispatch);
}

native::EAXCop* SoundAIView::GetLeader() const
{
    return mw05::GetField<native::EAXCop*>(m_object, mw05::layout::SoundAiLeader);
}

native::EAXCop* SoundAIView::GetLatestCop() const
{
    return mw05::GetField<native::EAXCop*>(m_object, mw05::layout::SoundAiLatestCop);
}

native::IPursuit* SoundAIView::GetPursuit() const
{
    return mw05::GetField<native::IPursuit*>(m_object, mw05::layout::SoundAiPursuit);
}

native::IPursuit* SoundAIView::GetAiPursuit() const
{
    return mw05::GetField<native::IPursuit*>(m_object, mw05::layout::SoundAiAiPursuit);
}

native::StrategyFlow* SoundAIView::GetStrategyFlow() const
{
    return mw05::GetField<native::StrategyFlow*>(m_object, mw05::layout::SoundAiStrategyFlow);
}

native::RoadblockFlow* SoundAIView::GetRoadblockFlow() const
{
    return mw05::GetField<native::RoadblockFlow*>(m_object, mw05::layout::SoundAiRoadblockFlow);
}

native::SetupFlow* SoundAIView::GetSetupFlow() const
{
    return mw05::GetField<native::SetupFlow*>(m_object, mw05::layout::SoundAiSetupFlow);
}

std::uint32_t SoundAIView::GetFlags() const
{
    return mw05::GetField<std::uint32_t>(m_object, mw05::layout::SoundAiFlags);
}

int SoundAIView::GetFocus() const
{
    return mw05::GetField<int>(m_object, mw05::layout::SoundAiFocus);
}

int SoundAIView::GetPursuitState() const
{
    return mw05::GetField<int>(m_object, mw05::layout::SoundAiPursuitState);
}

void SoundAIView::SetPursuit(native::IPursuit* value) const
{
    mw05::GetField<native::IPursuit*>(m_object, mw05::layout::SoundAiPursuit) = value;
}

void SoundAIView::SetPursuitState(int value) const
{
    mw05::GetField<int>(m_object, mw05::layout::SoundAiPursuitState) = value;
}

void SoundAIView::SetFocus(int value) const
{
    mw05::GetField<int>(m_object, mw05::layout::SoundAiFocus) = value;
}

void SoundAIView::SetFlags(std::uint32_t value) const
{
    mw05::GetField<std::uint32_t>(m_object, mw05::layout::SoundAiFlags) = value;
}

bool SoundAIView::DescribeVehiclePaint(native::IVehicle* vehicle) const
{
    using SoundAI = mw05::abi::SoundAI;
    auto*& description = mw05::GetField<VehiclePaintDescription*>(m_object, SoundAI::PaintDescription);
    if (!GameMemory::MatchesCode(SoundAI::DescribeVehiclePaint, SoundAI::DescribeVehiclePaintSignature) || !
        GameMemory::MatchesCode(SoundAI::Allocate, SoundAI::AllocateSignature))
    {
        return false;
    }
    if (!description)
    {
        // Use the allocator paired with SoundAI's native cleanup (652B00).
        description = static_cast<VehiclePaintDescription*>(GameMemory::GetRebasedFunction<void*(NFSMOD_CDECL*)(unsigned)>(
            SoundAI::Allocate
        )(sizeof(VehiclePaintDescription)));
    }
    if (!GameMemory::IsReadable(description, sizeof(VehiclePaintDescription)))
    {
        return false;
    }
    description->color = 0;
    description->flags = 0;
    GameMemory::GetRebasedFunction<bool(NFSMOD_THISCALL*)(void*, native::IVehicle*, VehiclePaintDescription*)>(
        SoundAI::DescribeVehiclePaint
    )(m_object, vehicle, description);

    return true;
}

void SoundAIView::SetHeat(int value) const
{
    mw05::GetField<int>(m_object, mw05::layout::SoundAiHeat) = value;
}

void SoundAIView::SetSpeedMph(float value) const
{
    mw05::GetField<float>(m_object, mw05::layout::SoundAiPerpSpeedMph) = value;
}

void SoundAIView::SetPosition(const Vector3& value) const
{
    mw05::GetField<Vector3>(m_object, mw05::abi::SoundAI::Position) = value;
}

void SoundAIView::SetHeading(const Vector3& value) const
{
    mw05::GetField<Vector3>(m_object, mw05::abi::SoundAI::Heading) = value;
}

void SoundAIView::SetDirection(int value) const
{
    mw05::GetField<int>(m_object, mw05::abi::SoundAI::Direction) = value;
}

void SoundAIView::SetStreet(int value) const
{
    mw05::GetField<int>(m_object, mw05::abi::SoundAI::Street) = value;
}

int SoundAIView::GetDirection() const
{
    return mw05::GetField<int>(m_object, mw05::abi::SoundAI::Direction);
}

int SoundAIView::GetStreet() const
{
    return mw05::GetField<int>(m_object, mw05::abi::SoundAI::Street);
}

VehiclePaintDescription* SoundAIView::GetPaintDescription() const
{
    return mw05::GetField<VehiclePaintDescription*>(m_object, mw05::abi::SoundAI::PaintDescription);
}

void* SoundAIView::GetModelAttributes() const
{
    return mw05::GetField<void*>(m_object, mw05::abi::SoundAI::ModelAttributes);
}

bool EAXCopView::IsValid() const
{
    if (!GameMemory::IsReadable(m_object, mw05::layout::EaxCopObjectSize))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(m_object);
    return table == reinterpret_cast<void**>(GameMemory::Rebase(mw05::address::vtable::EaxCop)) &&
           GameMemory::IsReadable(table, mw05::slot::EaxCopMethodCount * sizeof(void*));
}

std::uintptr_t EAXCopView::GetMethodAddress(std::size_t slot) const
{
    if (!IsValid() || slot >= mw05::slot::EaxCopMethodCount)
    {
        return 0u;
    }
    auto** table = *reinterpret_cast<void***>(m_object);
    return GameMemory::IsExecutableAddress(table[slot]) ? reinterpret_cast<std::uintptr_t>(table[slot]) : 0u;
}

bool EAXCopView::SetupBullhorn() const
{
    const auto function = GetMethodAddress(mw05::slot::EaxCopSetupBullhorn);
    if (function != GameMemory::Rebase(mw05::address::function::EaxCopSetupBullhorn) || !GameMemory::MatchesCode(
            mw05::address::function::EaxCopSetupBullhorn,
            mw05::profile::kExpectedEaxCopSetupBullhornPrologue
        ))
    {
        return false;
    }
    using Setup = void(NFSMOD_THISCALL*)(void*);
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
        GameMemory::GetRebasedFunction<void(NFSMOD_THISCALL*)(void*)>(report.method)(m_object);
    }
    else if (report.arguments == 1)
    {
        GameMemory::GetRebasedFunction<void(NFSMOD_THISCALL*)(void*, std::uint32_t)>(report.method)(m_object, argument);
    }
    else
    {
        GameMemory::GetRebasedFunction<void(NFSMOD_THISCALL*)(void*, std::uint32_t, std::uint32_t)>(report.method)(
            m_object,
            argument,
            secondArgument
        );
    }
    return true;
}

bool EAXCopView::ReportSpikeStripDeployment() const
{
    using Profile = mw05::abi::PoliceSpeech;
    // Same actor ID and selector used by EAXCop::RBApproach. Do not fabricate
    // a native roadblock or report TireBlow/RBEngage when merely placing a belt.
    if (!IsValid() || !GameMemory::IsReadable(m_object, Profile::ActorIdOffset + sizeof(std::uint32_t))
        || !GameMemory::MatchesCode(Profile::SubmitAddress, Profile::SubmitSignature)) return false;
    const std::uint32_t parameters[] = {mw05::GetField<std::uint32_t>(m_object, Profile::ActorIdOffset), 2};
    Profile::Submit(sizeof(parameters), parameters,
        reinterpret_cast<void*>(GameMemory::Rebase(Profile::ApproachDescriptor)),
        reinterpret_cast<void*>(GameMemory::Rebase(Profile::ApproachState)), m_object);
    return true;
}

bool EAXCopView::ReportLocation() const
{
    using Profile = mw05::abi::SoundAI;
    if (GetMethodAddress(Profile::ReportLocationSlot) != GameMemory::Rebase(Profile::ReportLocation) || !
        GameMemory::MatchesCode(Profile::ReportLocation, Profile::ReportLocationSignature))
    {
        return false;
    }
    GameMemory::GetRebasedFunction<void(NFSMOD_THISCALL*)(void*)>(Profile::ReportLocation)(m_object);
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
        slot = mw05::slot::EaxCopReportSuspectBrake;
        preferredAddress = mw05::address::function::EaxCopReportSuspectBrake;
        expected = mw05::profile::kExpectedEaxCopReportSuspectBrakePrologue;
        expectedSize = sizeof(mw05::profile::kExpectedEaxCopReportSuspectBrakePrologue);
        break;
    case EPoliceSuspectManeuver::UTurn:
        slot = mw05::slot::EaxCopReportSuspectUTurn;
        preferredAddress = mw05::address::function::EaxCopReportSuspectUTurn;
        expected = mw05::profile::kExpectedEaxCopReportSuspectUTurnPrologue;
        expectedSize = sizeof(mw05::profile::kExpectedEaxCopReportSuspectUTurnPrologue);
        break;
    case EPoliceSuspectManeuver::Behaviour:
        slot = mw05::slot::EaxCopReportSuspectBehaviour;
        preferredAddress = mw05::address::function::EaxCopReportSuspectBehaviour;
        expected = mw05::profile::kExpectedEaxCopReportSuspectBehaviourPrologue;
        expectedSize = sizeof(mw05::profile::kExpectedEaxCopReportSuspectBehaviourPrologue);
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
    GameMemory::GetRebasedFunction<void(NFSMOD_THISCALL*)(void*)>(preferredAddress)(m_object);
    return true;
}

bool EAXCopView::RegainVisual() const
{
    if (GetMethodAddress(mw05::slot::EaxCopRegainVisual) !=
        GameMemory::Rebase(mw05::address::function::EaxCopRegainVisual) || !GameMemory::MatchesCode(
            mw05::address::function::EaxCopRegainVisual,
            mw05::profile::kExpectedEaxCopRegainVisualPrologue
        ))
    {
        return false;
    }
    GameMemory::GetRebasedFunction<void(NFSMOD_THISCALL*)(void*)>(mw05::address::function::EaxCopRegainVisual)(m_object);
    return true;
}

bool EAXCopView::CanReportArrest() const
{
    return GetMethodAddress(mw05::slot::EaxCopReportArrest) == GameMemory::Rebase(
               mw05::address::function::EaxCopReportArrest
           ) && GameMemory::MatchesCode(
               mw05::address::function::EaxCopReportArrest,
               mw05::profile::kExpectedEaxCopReportArrest
           );
}

void EAXCopView::ReportArrest() const
{
    GameMemory::GetRebasedFunction<void(NFSMOD_THISCALL*)(void*)>(mw05::address::function::EaxCopReportArrest)(m_object);
}

bool EAXCopView::ExecuteStrategy() const
{
    using Profile = mw05::abi::SoundAI;
    if (GetMethodAddress(Profile::ExecuteStrategySlot) != GameMemory::Rebase(Profile::ExecuteStrategy) || !
        GameMemory::MatchesCode(Profile::ExecuteStrategy, Profile::ExecuteStrategySignature))
    {
        return false;
    }
    GameMemory::GetRebasedFunction<void(NFSMOD_THISCALL*)(void*)>(Profile::ExecuteStrategy)(m_object);
    return true;
}

bool EAXCopView::AnnounceStrategy(int formation) const
{
    using Profile = mw05::abi::SoundAI;
    if (GetMethodAddress(Profile::AnnounceStrategySlot) != GameMemory::Rebase(Profile::AnnounceStrategy) || !
        GameMemory::MatchesCode(Profile::AnnounceStrategy, Profile::AnnounceStrategySignature))
    {
        return false;
    }
    GameMemory::GetRebasedFunction<void(NFSMOD_THISCALL*)(void*, int)>(Profile::AnnounceStrategy)(m_object, formation);
    return true;
}

void EAXCopView::AttemptVehicleStop() const
{
    using Call = void(NFSMOD_THISCALL*)(void*);
    GameMemory::GetRebasedFunction<Call>(mw05::address::function::EaxCopAttemptVehicleStop)(m_object);
}

int EAXCopView::GetVoiceId() const
{
    return mw05::GetField<int>(m_object, mw05::layout::EaxCopState);
}

void EAXCopView::SetVoiceId(int state) const
{
    mw05::GetField<int>(m_object, mw05::layout::EaxCopState) = state;
}

void EAXCopView::SetObservation(float distance, bool hasSight) const
{
    mw05::GetField<float>(m_object, mw05::layout::EaxCopDistance) = distance;
    mw05::GetField<bool>(m_object, mw05::layout::EaxCopActive) = true;
    mw05::GetField<bool>(m_object, mw05::layout::EaxCopHasSight) = hasSight;
}

bool EAXCopView::HasSight() const
{
    return mw05::GetField<bool>(m_object, mw05::layout::EaxCopHasSight);
}

void EAXCopView::SetSight(bool visible) const
{
    mw05::GetField<bool>(m_object, mw05::layout::EaxCopHasSight) = visible;
}

void EAXCopView::SetActive(bool active) const
{
    mw05::GetField<bool>(m_object, mw05::layout::EaxCopActive) = active;
}
} // namespace cpa::nfs
