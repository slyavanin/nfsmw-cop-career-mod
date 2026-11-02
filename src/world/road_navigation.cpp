#include "world/road_navigation.hpp"
#include <NFSMODSDK/Game.MW05/Abi/RoadNavigation.h>
#include <NFSMODSDK/Game.MW05/MW05.h>
#include "platform/sdk.hpp"

namespace cpa::nfs
{
namespace
{
using Profile = mw05::abi::RoadNavigation;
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
    GameMemory::GetRebasedFunction<void(NFSMOD_THISCALL*)(void*)>(Profile::Construct)(m_storage);
    mw05::GetField<int>(m_storage, Profile::Type) = Profile::DirectionMode;
}

RoadNavigation::~RoadNavigation()
{
    GameMemory::GetRebasedFunction<void(NFSMOD_THISCALL*)(void*)>(Profile::Destroy)(m_storage);
}

bool RoadNavigation::Initialize(const Vector3& position, const Vector3& heading)
{
    using Init = void(NFSMOD_THISCALL*)(void*, const Vector3*, const Vector3*, bool, float);
    GameMemory::GetRebasedFunction<Init>(Profile::Initialize)(m_storage, &position, &heading, false, 1.0f);
    return IsValid();
}

void RoadNavigation::Advance(float distance, const Vector3& heading)
{
    using Advance = void(NFSMOD_THISCALL*)(void*, float, const Vector3*, float);
    GameMemory::GetRebasedFunction<Advance>(Profile::Advance)(m_storage, distance, &heading, 0.0f);
}

bool RoadNavigation::IsValid() const
{
    return mw05::GetField<std::uint8_t>(m_storage, Profile::Valid) != 0;
}

Vector3 RoadNavigation::GetPosition() const
{
    return mw05::GetField<Vector3>(m_storage, Profile::Position);
}

Vector3 RoadNavigation::GetHeading() const
{
    return mw05::GetField<Vector3>(m_storage, Profile::Heading);
}
} // namespace cpa::nfs
