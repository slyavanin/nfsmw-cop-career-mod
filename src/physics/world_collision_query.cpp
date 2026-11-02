#include "physics/world_collision_query.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>
#include <cmath>

namespace cpa::nfs
{
std::uint32_t WorldCollisionQueryView::GetExclusionMask() const
{
    return m_query->exclusions;
}

void WorldCollisionQueryView::SetExclusionMask(std::uint32_t mask) const
{
    m_query->exclusions = mask;
}

int WorldCollisionQueryView::Execute(CollisionSegment* segment, WorldCollisionResult* result, int flags) const
{
    using Query = int(NFSMOD_THISCALL*)(WorldCollisionQuery*, CollisionSegment*, WorldCollisionResult*, int);
    return GameMemory::GetRebasedFunction<Query>(mw05::address::function::QueryWorldCollision)(
        m_query,
        segment,
        result,
        flags
    );
}

bool WorldCollisionQueryView::IsSupported()
{
    return GameMemory::MatchesCode(mw05::address::function::QueryWorldCollision, mw05::profile::kExpectedQueryWorldCollision);
}

int WorldCollisionQueryView::Trace(
    const Vector3& from,
    const Vector3& to,
    std::uint32_t exclusions,
    std::uint32_t flags,
    int mode
)
{
    if (!IsSupported())
    {
        return -1;
    }
    CollisionSegment segment{{from.x, from.y, from.z, 0.0f, to.x, to.y, to.z, 0.0f}};
    for (float coordinate : segment.coordinates)
    {
        if (!std::isfinite(coordinate))
        {
            return -1;
        }
    }
    WorldCollisionQuery query{exclusions, flags};
    WorldCollisionResult result{};
    return WorldCollisionQueryView(&query).Execute(&segment, &result, mode);
}
} // namespace cpa::nfs
