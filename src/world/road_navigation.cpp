#include "world/road_navigation.hpp"
#include "platform/mw05/road_navigation.hpp"
#include "platform/mw05/native.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"

namespace cpa::nfs
{
namespace
{
using Profile = game::mw05::RoadNavigation;
}

bool RoadNavigation::IsAvailable()
{
    return GameMemory::MatchesCode(Profile::Construct, Profile::ConstructSignature) &&
           GameMemory::MatchesCode(Profile::Destroy, Profile::DestroySignature) && GameMemory::MatchesCode(
               Profile::Initialize,
               Profile::InitializeSignature
           ) && GameMemory::MatchesCode(Profile::Advance, Profile::AdvanceSignature);
}

RoadNavigation::RoadNavigation()
{
    GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(void*)>(Profile::Construct)(m_storage);
    game::GetField<int>(m_storage, Profile::Type) = Profile::DirectionMode;
}

RoadNavigation::~RoadNavigation()
{
    GameMemory::GetRebasedFunction<void(CPA_THISCALL*)(void*)>(Profile::Destroy)(m_storage);
}

bool RoadNavigation::Initialize(const Vector3& position, const Vector3& heading)
{
    using Init = void(CPA_THISCALL*)(void*, const Vector3*, const Vector3*, bool, float);
    GameMemory::GetRebasedFunction<Init>(Profile::Initialize)(m_storage, &position, &heading, false, 1.0f);
    return IsValid();
}

void RoadNavigation::Advance(float distance, const Vector3& heading)
{
    using Advance = void(CPA_THISCALL*)(void*, float, const Vector3*, float);
    GameMemory::GetRebasedFunction<Advance>(Profile::Advance)(m_storage, distance, &heading, 0.0f);
}

bool RoadNavigation::IsValid() const
{
    return game::GetField<std::uint8_t>(m_storage, Profile::Valid) != 0;
}

Vector3 RoadNavigation::GetPosition() const
{
    return game::GetField<Vector3>(m_storage, Profile::Position);
}

Vector3 RoadNavigation::GetHeading() const
{
    return game::GetField<Vector3>(m_storage, Profile::Heading);
}
} // namespace cpa::nfs
