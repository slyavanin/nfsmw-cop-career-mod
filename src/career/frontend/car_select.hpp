#pragma once

#include <cstddef>
#include <cstdint>
#include "platform/mw05/layouts.hpp"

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
struct CarSelectEntry final
{
    std::uint32_t key;
    bool locked;
};

// Bounded borrowed cursor. Invalid nodes and the sentinel end iteration.
// Consume during one callback; never keep it across list/package replacement.
class CarSelectIterator final
{
public:
    bool Next(CarSelectEntry& entry);

private:
    friend class CarSelectView;
    friend class CarSelectListView;
    CarSelectNode* m_sentinel = nullptr;
    CarSelectNode* m_next = nullptr;
    std::size_t m_remaining = 0;
};

// Borrowed native list. Explicit Clear releases nodes with the game's allocator.
class CarSelectListView final
{
public:
    explicit CarSelectListView(
    CarSelectNode* sentinel) :
        m_sentinel(sentinel)
    {
    }
    void Append(CarSelectNode* node) const;
    void Clear() const;
    CarSelectIterator GetEntries(std::size_t limit) const;

private:
    CarSelectNode* m_sentinel;
};

// Borrowed frontend screen. Resolve it again after package transitions.
// Local view operations; no complete native C++ screen layout is asserted.
class CarSelectView final
{
public:
    explicit CarSelectView(
    void* screen) :
        m_screen(screen)
    {
    }
    const char* GetPackageName() const;
    std::uint32_t GetSelectedKey() const;
    CarSelectIterator GetEntries() const;
    bool SetSelectedLocked(bool locked) const;

    // Native allocator and list ownership. Replaces the old list, clears its
    // selection pointer, and leaves an empty list if allocation fails.
    bool ReplaceCatalog(const CarSelectEntry* entries, std::size_t count) const;
    // Clamp the remembered index; invoke native selection only for a nonempty list.
    void RestoreSelection(std::size_t count) const;

private:
    void* m_screen = nullptr;
};
} // namespace cpa::nfs
