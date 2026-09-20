#pragma once
#include "core/vector3.hpp"
#include <cstdint>
#include <cstddef>
#include "platform/mw05/layouts.hpp"
#include "platform/mw05/constants.hpp"
namespace cpa::nfs
{
// Layouts mirror the scratch buffers already used by Trace. Hit fields are opaque.
struct WorldCollisionQuery final
{
    std::uint32_t exclusions;
    std::uint32_t flags;
};
struct alignas(
game::layout::NativeVectorAlignment) CollisionSegment final
{
    float coordinates[game::world_collision::SegmentFloatCount];
};
struct alignas(
game::layout::NativeVectorAlignment) WorldCollisionResult final
{
    std::uint8_t storage[game::layout::WorldCollisionResultSize];
};
static_assert(sizeof(WorldCollisionQuery) == game::world_collision::QueryWordCount * sizeof(std::uint32_t));
static_assert(sizeof(CollisionSegment) == game::world_collision::SegmentFloatCount * sizeof(float));
static_assert(offsetof(WorldCollisionQuery, flags) == sizeof(std::uint32_t));
// Native query contains exclusion mask and flags. Hit layout stays opaque.
// Borrowed instances are only valid for the current synchronous call.
class WorldCollisionQueryView final
{
public:
    explicit WorldCollisionQueryView(
    WorldCollisionQuery* query) :
        m_query(query)
    {
    }
    std::uint32_t GetExclusionMask() const;
    void SetExclusionMask(std::uint32_t mask) const;
    int Execute(CollisionSegment* segment, WorldCollisionResult* result, int flags) const;
    static bool IsSupported();
    // Owns scratch storage for one call. Coordinates are physics-space, Y up.
    // -1 indicates invalid input or unsupported native code, 0 no collision.
    static int Trace(const Vector3& from, const Vector3& to, std::uint32_t exclusions, std::uint32_t flags, int mode);

private:
    WorldCollisionQuery* m_query;
};
} // namespace cpa::nfs
