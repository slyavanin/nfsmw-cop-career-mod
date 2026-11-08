#pragma once
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Audio/PoliceSpeechEvents.h>
#include <array>
#include <cstdint>

namespace cpa
{
// Values only: no actor, vehicle or world pointers survive a retry.
class PoliceReportQueue
{
public:
    struct Entry
    {
        bool pending = false;
        nfs::PoliceSpeechEvent event{};
        std::uint32_t argument = 0, secondArgument = 0;
        std::uint32_t expires = 0, retryAt = 0;
        nfs::SpeechDelivery lastResult = nfs::SpeechDelivery::ContextNotReady;
        bool reported = false;
        bool finiteLifetime = false;
    };

    void Clear()
    {
        m_entries = {};
    }

    void Cancel(nfs::PoliceSpeechEvent event)
    {
        for (auto& entry : m_entries)
        {
            if (entry.event == event)
            {
                entry.pending = false;
            }
        }
    }

    bool Push(nfs::PoliceSpeechEvent event, std::uint32_t a, std::uint32_t b, std::uint32_t now, std::uint32_t lifetime)
    {
        if (event >= nfs::PoliceSpeechEvent::Count)
        {
            return false;
        }
        Entry* free = nullptr;
        for (auto& entry : m_entries)
        {
            if (entry.pending && entry.finiteLifetime && IsDue(now, entry.expires))
            {
                entry.pending = false;
            }
            if (entry.pending && entry.event == event && entry.argument == a && entry.secondArgument == b)
            {
                return true; // Do not extend stale observations with repeated calls.
            }
            if (!entry.pending && !free)
            {
                free = &entry;
            }
        }
        if (!free)
        {
            for (auto& entry : m_entries)
            {
                if (nfs::GetPoliceSpeechSpec(entry.event).priority > nfs::GetPoliceSpeechSpec(event).priority && (
                        !free || nfs::GetPoliceSpeechSpec(entry.event).priority > nfs::GetPoliceSpeechSpec(free->event).
                        priority))
                {
                    free = &entry;
                }
            }
        }
        if (!free)
        {
            return false;
        }
        *free = {true, event, a, b, now + lifetime, now};
        free->finiteLifetime = lifetime != 0;
        return true;
    }

    Entry* GetNext(std::uint32_t now, bool cooldown)
    {
        Entry* best = nullptr;
        for (auto& entry : m_entries)
        {
            if (!entry.pending)
            {
                continue;
            }
            if (entry.finiteLifetime && IsDue(now, entry.expires))
            {
                entry.pending = false;
                continue;
            }
            if (cooldown && entry.event != nfs::PoliceSpeechEvent::VehicleDescription && nfs::GetPoliceSpeechSpec(
                    entry.event
                ).priority != 0)
            {
                entry.pending = false;
                continue;
            }
            if (cooldown && entry.event == nfs::PoliceSpeechEvent::VehicleDescription)
            {
                continue;
            }
            if (!IsDue(now, entry.retryAt))
            {
                continue;
            }
            if (!best || nfs::GetPoliceSpeechSpec(entry.event).priority < nfs::GetPoliceSpeechSpec(best->event).priority
                || (entry.event == nfs::PoliceSpeechEvent::VehicleDescription && nfs::GetPoliceSpeechSpec(best->event).
                    priority > 0))
            {
                best = &entry;
            }
        }
        return best;
    }

    static bool IsDue(std::uint32_t now, std::uint32_t deadline)
    {
        return static_cast<std::int32_t>(now - deadline) >= 0;
    }

private:
    std::array<Entry, 32> m_entries{};
};
}
