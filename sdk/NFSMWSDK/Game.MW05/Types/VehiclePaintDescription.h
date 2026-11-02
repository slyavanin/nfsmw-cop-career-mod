#pragma once

#include <cstdint>

namespace NFSMWSDK::MW05
{
// Native SoundAI-owned record, released by its existing cleanup path.
struct VehiclePaintDescription final
{
    std::uint32_t color;
    std::uint32_t flags;
};

static_assert(sizeof(VehiclePaintDescription) == 8);
} // namespace NFSMWSDK::MW05
