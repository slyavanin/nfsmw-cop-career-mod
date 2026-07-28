#pragma once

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
    bool RequestSwitch(
        void* pPreviousTarget,
        void* pRequestedTarget,
        DWORD dwTimestamp);
    void MarkDispatched();
    bool CompleteIfMatches(void* pActiveTarget);

    bool HasRequest() const;
    bool IsInProgress() const;
    void* GetPreviousTarget() const;
    void* GetRequestedTarget() const;
    DWORD GetRequestedAt() const;

private:
    bool m_bNextKeyDown = false;
    bool m_bInProgress = false;
    void* m_pPreviousTarget = nullptr;
    void* m_pRequestedTarget = nullptr;
    DWORD m_dwRequestedAt = 0;
};

} // namespace cpa
