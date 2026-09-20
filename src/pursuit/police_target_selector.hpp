#pragma once

#include "platform/mw05/types.hpp"

#include <windows.h>

namespace cpa
{
// Owns the input edge and the short transaction that moves PlayerCar from one
// native AIPursuit to another. It never owns either racer or pursuit object.
class PoliceTargetSelector final
{
public:
    void Reset();
    void CancelSwitch();

    bool ObserveNextKey(bool bDown);
    bool RequestSwitch(native::ISimable* pPreviousTarget, native::ISimable* pRequestedTarget, DWORD dwTimestamp);
    void MarkDispatched();
    bool CompleteIfMatches(native::ISimable* pActiveTarget);

    bool HasRequest() const;
    bool IsInProgress() const;
    native::ISimable* GetPreviousTarget() const;
    native::ISimable* GetRequestedTarget() const;
    DWORD GetRequestedAt() const;

private:
    bool m_bNextKeyDown = false;
    bool m_bInProgress = false;
    native::ISimable* m_pPreviousTarget = nullptr;
    native::ISimable* m_pRequestedTarget = nullptr;
    DWORD m_dwRequestedAt = 0;
};
} // namespace cpa
