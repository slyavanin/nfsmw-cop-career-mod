#pragma once

#include "platform/mw05/layouts.hpp"

#include <cstdint>

namespace cpa::nfs
{
struct CarSelectNode final
{
    CarSelectNode* next;
    CarSelectNode* previous;
    std::uint32_t key;
    std::uint8_t locked;
    std::uint8_t padding[game::layout::CarSelectNodePadding];
};

static_assert(sizeof(CarSelectNode) == game::layout::CarSelectNodeSize);

} // namespace cpa::nfs
