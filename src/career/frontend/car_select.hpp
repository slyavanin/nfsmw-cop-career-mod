#pragma once
#include "platform/sdk.hpp"

#include <cstddef>
#include <cstdint>
#include <NFSMODSDK/Game.MW05/Types/CarSelectNode.h>

namespace cpa::nfs
{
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
    bool ReadNext(CarSelectEntry& entry);

private:
    friend class CarSelectView;
    friend class CarSelectListView;
    native::CarSelectNode* m_sentinel = nullptr;
    native::CarSelectNode* m_next = nullptr;
    std::size_t m_remaining = 0;
};

// Borrowed native list. Explicit Clear releases nodes with the game's allocator.
class CarSelectListView final
{
public:
    explicit CarSelectListView(native::CarSelectNode* sentinel) :
        m_sentinel(sentinel)
    {
    }

    void Append(native::CarSelectNode* node) const;
    void Clear() const;
    CarSelectIterator GetEntries(std::size_t limit) const;

private:
    native::CarSelectNode* m_sentinel;
};

// Borrowed frontend screen. Resolve it again after package transitions.
// Local view operations; no complete native C++ screen layout is asserted.
class CarSelectView final
{
public:
    explicit CarSelectView(void* screen) :
        m_screen(screen)
    {
    }

    const char* GetPackageName() const;
    std::uint32_t GetSelectedKey() const;
    CarSelectIterator GetEntries() const;
    bool SetSelectedLocked(bool locked) const;
    bool ReplaceCatalog(const CarSelectEntry* entries, std::size_t count) const;

    // Clamp the remembered index; invoke native selection only for a nonempty list.
    void RestoreSelection(std::size_t count) const;

private:
    void* m_screen = nullptr;
};
} // namespace cpa::nfs
