#pragma once

#include <NFSMWSDK/Game.MW05/Constants.h>
#include <NFSMWSDK/Game.MW05/Layouts.h>

#include <cstddef>
#include <cstdint>

namespace NFSMWSDK::MW05
{
// Layouts mirror the scratch buffers already used by Trace. Hit fields are opaque.
struct WorldCollisionQuery final
{
    std::uint32_t exclusions;
    std::uint32_t flags;
};

struct alignas(layout::NativeVectorAlignment) CollisionSegment final
{
    float coordinates[world_collision::SegmentFloatCount];
};

struct alignas(layout::NativeVectorAlignment) WorldCollisionResult final
{
    std::uint8_t storage[layout::WorldCollisionResultSize];
};

static_assert(sizeof(WorldCollisionQuery) == world_collision::QueryWordCount * sizeof(std::uint32_t));
static_assert(sizeof(CollisionSegment) == world_collision::SegmentFloatCount * sizeof(float));
static_assert(offsetof(WorldCollisionQuery, flags) == sizeof(std::uint32_t));
} // namespace NFSMWSDK::MW05
