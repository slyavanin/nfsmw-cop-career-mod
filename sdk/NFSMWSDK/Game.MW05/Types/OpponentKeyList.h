#pragma once

#include <cstdint>

namespace NFSMWSDK::MW05
{
struct KeyNode
{
    KeyNode* next;
    KeyNode* previous;
    std::uint32_t key;
};

struct KeyList
{
    std::uint32_t allocator = 0;
    KeyNode* head = nullptr;
    std::uint32_t size = 0;
};

static_assert(sizeof(KeyList) == 12);
} // namespace NFSMWSDK::MW05
