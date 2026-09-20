#pragma once

#include <cstddef>
#include <cstdint>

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
    bool Next(CarSelectEntry& entry);

private:
    friend class CarSelectView;
    void* m_sentinel = nullptr;
    void* m_next = nullptr;
    std::size_t m_remaining = 0;
};

// Borrowed frontend screen. Resolve it again after package transitions.
// Local view operations; no complete native C++ screen layout is asserted.
class CarSelectView final
{
public:
    explicit CarSelectView(void* screen) : m_screen(screen) {}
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
