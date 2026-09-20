#include "physics/world_collision_query.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/executable_profile.hpp"
#include <cmath>
namespace cpa::nfs
{
std::uint32_t WorldCollisionQueryView::GetExclusionMask() const
{
    return *static_cast<std::uint32_t*>(m_query);
}
void WorldCollisionQueryView::SetExclusionMask(
std::uint32_t mask) const
{
    *static_cast<std::uint32_t*>(m_query) = mask;
}
bool WorldCollisionQueryView::IsSupported()
{
    return GameMemory::MatchesCode(game::address::function::QueryWorldCollision, profile::kExpectedQueryWorldCollision);
}
int WorldCollisionQueryView::Execute(
void* segment, void* result, int flags) const
{
    using Query = int(CPA_THISCALL*)(void*, void*, void*, int);
    return GameMemory::RebasedFunction<Query>(game::address::function::QueryWorldCollision)(
    m_query, segment, result, flags);
}
int WorldCollisionQueryView::Trace(
const Vector3& from, const Vector3& to, std::uint32_t exclusions, std::uint32_t flags, int mode)
{
    if (!IsSupported())
        return -1;
    alignas(game::layout::NativeVectorAlignment) float segment[game::world_collision::SegmentFloatCount] = {
    from.x, from.y, from.z, 0.0f, to.x, to.y, to.z, 0.0f};
    for (float coordinate : segment)
        if (!std::isfinite(coordinate))
            return -1;
    std::uint32_t query[game::world_collision::QueryWordCount] = {exclusions, flags};
    alignas(game::layout::NativeVectorAlignment) std::uint8_t result[game::layout::WorldCollisionResultSize]{};
    return WorldCollisionQueryView(query).Execute(segment, result, mode);
}
} // namespace cpa::nfs
