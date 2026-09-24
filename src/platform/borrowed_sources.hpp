#pragma once
#include "platform/critical_section.hpp"
#include <array>
#include <cstddef>

namespace cpa
{
// Ordered, non-owning providers. Removal waits for in-flight callbacks.
// Callbacks must not mutate source registries or wait for their mutation.
// Borrowed results must remain valid after dispatch releases the lock.
template <class Callback, std::size_t Capacity = 16>
class BorrowedSources final
{
public:
    bool Add(Callback callback, void* owner)
    {
        const ScopedCriticalSection guard(m_lock);
        if (!callback || !owner)
        {
            return false;
        }
        for (std::size_t i = 0; i < m_count; ++i)
        {
            if (m_entries[i].owner == owner)
            {
                return m_entries[i].callback == callback;
            }
        }
        if (m_count == Capacity)
        {
            return false;
        }
        m_entries[m_count++] = {callback, owner};
        return true;
    }

    void Remove(void* owner)
    {
        const ScopedCriticalSection guard(m_lock);
        for (std::size_t i = 0; i < m_count; ++i)
        {
            if (m_entries[i].owner != owner)
            {
                continue;
            }
            for (std::size_t j = i + 1; j < m_count; ++j)
            {
                m_entries[j - 1] = m_entries[j];
            }
            m_entries[--m_count] = {};
            return;
        }
    }

    template <class... Args>
    bool Resolve(Args&&... args) const
    {
        const ScopedCriticalSection guard(m_lock);
        for (std::size_t i = 0; i < m_count; ++i)
        {
            if (m_entries[i].callback(m_entries[i].owner, args...))
            {
                return true;
            }
        }
        return false;
    }

private:
    mutable CriticalSection m_lock;

    struct Entry
    {
        Callback callback = nullptr;
        void* owner = nullptr;
    };

    std::array<Entry, Capacity> m_entries{};
    std::size_t m_count = 0;
};
}
