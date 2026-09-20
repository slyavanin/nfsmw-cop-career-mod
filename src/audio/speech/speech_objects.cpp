#include "audio/speech/speech_objects.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/sound_ai.hpp"
#include "platform/mw05/executable_profile.hpp"
namespace cpa::nfs
{
native::IActivity* SoundAIView::GetActivity() const
{
    if (!IsValid())
    {
        return nullptr;
    }
    return reinterpret_cast<native::IActivity*>(
    static_cast<std::uint8_t*>(m_object) + game::layout::SoundAiActivityInterface);
}

SoundAIView SoundAIView::FromActivity(
native::IActivity* activity)
{
    if (!IsSupportedActivity(activity))
    {
        return SoundAIView{};
    }
    auto* primary = reinterpret_cast<std::uint8_t*>(activity) - game::layout::SoundAiActivityInterface;
    return SoundAIView(primary);
}

bool SoundAIView::IsSupportedActivity(
native::IActivity* activity)
{
    if (!GameMemory::IsReadable(activity))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(activity);
    if (
    table != reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::SoundAiActivity)) ||
    !GameMemory::IsReadable(table + game::slot::ActivityDetach, sizeof(void*)))
    {
        return false;
    }
    return table[game::slot::ActivityAttach] ==
           reinterpret_cast<void*>(GameMemory::Rebase(game::address::function::SoundAiActivityAttach)) &&
           table[game::slot::ActivityDetach] ==
           reinterpret_cast<void*>(GameMemory::Rebase(game::address::function::SoundAiActivityDetach)) &&
           GameMemory::IsExecutableAddress(table[game::slot::ActivityAttach]) &&
           GameMemory::IsExecutableAddress(table[game::slot::ActivityDetach]);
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
    auto* activity =
    reinterpret_cast<native::IActivity*>(static_cast<std::uint8_t*>(m_object) + game::layout::SoundAiActivityInterface);
    return IsSupportedActivity(activity);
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


std::uintptr_t EAXCopView::GetMethodAddress(
std::size_t slot) const
{
    if (!IsValid() || slot >= game::slot::EaxCopMethodCount)
        return 0u;
    auto** table = *static_cast<void***>(m_object);
    return GameMemory::IsExecutableAddress(table[slot]) ? reinterpret_cast<std::uintptr_t>(table[slot]) : 0u;
}
bool EAXCopView::SetupBullhorn() const
{
    const auto function = GetMethodAddress(game::slot::EaxCopSetupBullhorn);
    if (
    function != GameMemory::Rebase(game::address::function::EaxCopSetupBullhorn) ||
    !GameMemory::MatchesCode(
    game::address::function::EaxCopSetupBullhorn, profile::kExpectedEaxCopSetupBullhornPrologue))
        return false;
    using Setup = void(CPA_THISCALL*)(void*);
    reinterpret_cast<Setup>(function)(m_object);
    return true;
}
void EAXCopView::AttemptVehicleStop() const
{
    using Call = void(CPA_THISCALL*)(void*);
    GameMemory::RebasedFunction<Call>(game::address::function::EaxCopAttemptVehicleStop)(m_object);
}
int EAXCopView::GetState() const
{
    return game::Field<int>(m_object, game::layout::EaxCopState);
}
void EAXCopView::SetState(
int state) const
{
    game::Field<int>(m_object, game::layout::EaxCopState) = state;
}
bool EAXCopView::HasSight() const
{
    return game::Field<bool>(m_object, game::layout::EaxCopHasSight);
}
void EAXCopView::SetObservation(
float distance, bool hasSight) const
{
    game::Field<float>(m_object, game::layout::EaxCopDistance) = distance;
    game::Field<bool>(m_object, game::layout::EaxCopActive) = true;
    game::Field<bool>(m_object, game::layout::EaxCopHasSight) = hasSight;
}
void* SoundAIView::GetDispatcher() const
{
    return game::Field<void*>(m_object, game::layout::SoundAiDispatch);
}
void* SoundAIView::GetLeader() const
{
    return game::Field<void*>(m_object, game::layout::SoundAiLeader);
}
void* SoundAIView::GetLatestCop() const
{
    return game::Field<void*>(m_object, game::layout::SoundAiLatestCop);
}
native::IPursuit* SoundAIView::GetPursuit() const
{
    return game::Field<native::IPursuit*>(m_object, game::layout::SoundAiPursuit);
}
void* SoundAIView::GetAiPursuit() const
{
    return game::Field<void*>(m_object, game::layout::SoundAiAiPursuit);
}
void* SoundAIView::GetStrategyFlow() const
{
    return game::Field<void*>(m_object, game::layout::SoundAiStrategyFlow);
}
void* SoundAIView::GetRoadblockFlow() const
{
    return game::Field<void*>(m_object, game::layout::SoundAiRoadblockFlow);
}
void* SoundAIView::GetSetupFlow() const
{
    return game::Field<void*>(m_object, game::layout::SoundAiSetupFlow);
}
std::uint32_t SoundAIView::GetFlags() const
{
    return game::Field<std::uint32_t>(m_object, game::layout::SoundAiFlags);
}
int SoundAIView::GetFocus() const
{
    return game::Field<int>(m_object, game::layout::SoundAiFocus);
}
int SoundAIView::GetPursuitState() const
{
    return game::Field<int>(m_object, game::layout::SoundAiPursuitState);
}
void SoundAIView::SetPursuit(
native::IPursuit* value) const
{
    game::Field<native::IPursuit*>(m_object, game::layout::SoundAiPursuit) = value;
}
void SoundAIView::SetPursuitState(
int value) const
{
    game::Field<int>(m_object, game::layout::SoundAiPursuitState) = value;
}
void SoundAIView::SetFocus(
int value) const
{
    game::Field<int>(m_object, game::layout::SoundAiFocus) = value;
}
void SoundAIView::SetFlags(
std::uint32_t value) const
{
    game::Field<std::uint32_t>(m_object, game::layout::SoundAiFlags) = value;
}
bool SoundAIView::DescribeVehiclePaint(
native::IVehicle* vehicle) const
{
    using SoundAI = game::mw05::SoundAI;
    auto*& description = game::Field<void*>(m_object, SoundAI::PaintDescription);
    if (
    !GameMemory::MatchesCode(SoundAI::DescribeVehiclePaint, SoundAI::DescribeVehiclePaintSignature) ||
    !GameMemory::MatchesCode(SoundAI::Allocate, SoundAI::AllocateSignature))
    {
        return false;
    }
    if (!description)
    {
        // Use the allocator paired with SoundAI's native cleanup (652B00).
        description = GameMemory::RebasedFunction<void*(CPA_CDECL*)(unsigned)>(SoundAI::Allocate)(8u);
    }
    if (!GameMemory::IsReadable(description, 8))
    {
        return false;
    }
    game::Field<std::uint32_t>(description, SoundAI::DescriptionColor) = 0;
    game::Field<std::uint32_t>(description, SoundAI::DescriptionFlags) = 0;
    GameMemory::RebasedFunction<bool(CPA_THISCALL*)(void*, native::IVehicle*, void*)>(SoundAI::DescribeVehiclePaint)(
    m_object, vehicle, description);

    return true;
}
void SoundAIView::SetHeat(
int value) const
{
    game::Field<int>(m_object, game::layout::SoundAiHeat) = value;
}
void SoundAIView::SetSpeedMph(
float value) const
{
    game::Field<float>(m_object, game::layout::SoundAiPerpSpeedMph) = value;
}
void SoundAIView::SetPosition(
const Vector3& value) const
{
    game::Field<Vector3>(m_object, game::mw05::SoundAI::Position) = value;
}
void SoundAIView::SetHeading(
const Vector3& value) const
{
    game::Field<Vector3>(m_object, game::mw05::SoundAI::Heading) = value;
}
void SoundAIView::SetDirection(
int value) const
{
    game::Field<int>(m_object, game::mw05::SoundAI::Direction) = value;
}
void SoundAIView::SetStreet(
int value) const
{
    game::Field<int>(m_object, game::mw05::SoundAI::Street) = value;
}
int SoundAIView::GetDirection() const
{
    return game::Field<int>(m_object, game::mw05::SoundAI::Direction);
}
int SoundAIView::GetStreet() const
{
    return game::Field<int>(m_object, game::mw05::SoundAI::Street);
}
void* SoundAIView::GetPaintDescription() const
{
    return game::Field<void*>(m_object, game::mw05::SoundAI::PaintDescription);
}
void* SoundAIView::GetModelAttributes() const
{
    return game::Field<void*>(m_object, game::mw05::SoundAI::ModelAttributes);
}
void EAXCopView::SetSight(
bool visible) const
{
    game::Field<bool>(m_object, game::layout::EaxCopHasSight) = visible;
}
void EAXCopView::SetActive(
bool active) const
{
    game::Field<bool>(m_object, game::layout::EaxCopActive) = active;
}
} // namespace cpa::nfs
