#pragma once

#include <NFSMWSDK/Game.MW05/Layouts.h>

#include <cstdint>

namespace NFSMWSDK::MW05
{
struct CarSelectNode final
{
    CarSelectNode* next;
    CarSelectNode* previous;
    std::uint32_t key;
    std::uint8_t locked;
    std::uint8_t padding[MW05::layout::CarSelectNodePadding];
};

static_assert(sizeof(CarSelectNode) == MW05::layout::CarSelectNodeSize);

} // namespace NFSMWSDK::MW05
