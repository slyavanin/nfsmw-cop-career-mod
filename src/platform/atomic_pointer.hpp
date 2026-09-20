#pragma once

#include <windows.h>

namespace cpa
{
// Typed object identity with the existing Win32 interlocked ordering.
// The erased storage is private to the PVOID API boundary.
template <typename T>
class AtomicPointer final
{
public:
    AtomicPointer() = default;
    AtomicPointer(const AtomicPointer&) = delete;
    AtomicPointer& operator=(const AtomicPointer&) = delete;

    T* Load() const
    {
        return static_cast<T*>(InterlockedCompareExchangePointer(&m_value, nullptr, nullptr));
    }

    T* Exchange(T* value)
    {
        return static_cast<T*>(InterlockedExchangePointer(&m_value, value));
    }

    // Returns the previous value, exactly like InterlockedCompareExchangePointer.
    T* CompareExchange(T* value, T* expected)
    {
        return static_cast<T*>(InterlockedCompareExchangePointer(&m_value, value, expected));
    }

private:
    mutable void* volatile m_value = nullptr;
};
} // namespace cpa
