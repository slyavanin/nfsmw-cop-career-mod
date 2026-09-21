#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace cpa
{
// Non-owning, synchronous gameplay-thread observers (CryGame listener style).
// Remove before destroying a listener. Removal during dispatch is supported;
// additions, including a removed/re-added address, wait for the next dispatch.
template <class Listener>
class Listeners final
{
    struct Entry
    {
        Listener* listener;
        std::uint64_t serial;
    };

    std::vector<Entry> m_entries;
    std::uint64_t m_serial = 0;

public:
    Listeners() = default;
    Listeners(const Listeners&) = delete;
    Listeners& operator=(const Listeners&) = delete;

    void AddListener(Listener* listener)
    {
        if (!listener)
        {
            return;
        }
        for (const auto& entry : m_entries)
        {
            if (entry.listener == listener)
            {
                return;
            }
        }
        m_entries.push_back({listener, ++m_serial});
    }

    void RemoveListener(Listener* listener)
    {
        m_entries.erase(
            std::remove_if(
                m_entries.begin(),
                m_entries.end(),
                [listener](const Entry& entry)
                {
                    return entry.listener == listener;
                }
            ),
            m_entries.end()
        );
    }

    template <class Notify>
    void NotifyListeners(Notify notify)
    {
        const auto snapshot = m_entries;
        for (const auto& entry : snapshot)
        {
            const auto current = std::find_if(
                m_entries.begin(),
                m_entries.end(),
                [&entry](const Entry& candidate)
                {
                    return candidate.serial == entry.serial;
                }
            );
            if (current != m_entries.end())
            {
                notify(*entry.listener);
            }
        }
    }
};
} // namespace cpa
