#pragma once
#include <windows.h>

namespace cpa
{
class CriticalSection final
{
public:
    CriticalSection()
    {
        InitializeCriticalSection(&m_section);
    }

    ~CriticalSection()
    {
        DeleteCriticalSection(&m_section);
    }

    CriticalSection(const CriticalSection&) = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;

    void Lock()
    {
        EnterCriticalSection(&m_section);
    }

    void Unlock()
    {
        LeaveCriticalSection(&m_section);
    }

private:
    CRITICAL_SECTION m_section{};
};

class ScopedCriticalSection final
{
public:
    explicit ScopedCriticalSection(CriticalSection& section) :
        m_section(section)
    {
        m_section.Lock();
    }

    ~ScopedCriticalSection()
    {
        m_section.Unlock();
    }

    ScopedCriticalSection(const ScopedCriticalSection&) = delete;
    ScopedCriticalSection& operator=(const ScopedCriticalSection&) = delete;

private:
    CriticalSection& m_section;
};
}
