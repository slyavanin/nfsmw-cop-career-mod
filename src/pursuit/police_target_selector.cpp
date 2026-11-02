#include "platform/sdk.hpp"
#include "pursuit/police_target_selector.hpp"

namespace cpa
{
void PoliceTargetSelector::Reset()
{
    m_bNextKeyDown = false;
    CancelSwitch();
}

void PoliceTargetSelector::CancelSwitch()
{
    m_bInProgress = false;
    m_pPreviousTarget = nullptr;
    m_pRequestedTarget = nullptr;
    m_dwRequestedAt = 0;
}

bool PoliceTargetSelector::ObserveNextKey(bool bDown)
{
    const bool bPressed = bDown && !m_bNextKeyDown;
    m_bNextKeyDown = bDown;
    return bPressed;
}

bool PoliceTargetSelector::RequestSwitch(
    native::ISimable* pPreviousTarget,
    native::ISimable* pRequestedTarget,
    DWORD dwTimestamp
)
{
    if (!pPreviousTarget || !pRequestedTarget || pPreviousTarget == pRequestedTarget)
    {
        return false;
    }

    m_pPreviousTarget = pPreviousTarget;
    m_pRequestedTarget = pRequestedTarget;
    m_dwRequestedAt = dwTimestamp;
    m_bInProgress = false;
    return true;
}

void PoliceTargetSelector::MarkDispatched()
{
    if (m_pRequestedTarget)
    {
        m_bInProgress = true;
    }
}

bool PoliceTargetSelector::CompleteIfMatches(native::ISimable* pActiveTarget)
{
    if (!m_bInProgress || !pActiveTarget || pActiveTarget != m_pRequestedTarget)
    {
        return false;
    }

    CancelSwitch();
    return true;
}

bool PoliceTargetSelector::HasRequest() const
{
    return m_pRequestedTarget != nullptr;
}

bool PoliceTargetSelector::IsInProgress() const
{
    return m_bInProgress;
}

native::ISimable* PoliceTargetSelector::GetPreviousTarget() const
{
    return m_pPreviousTarget;
}

native::ISimable* PoliceTargetSelector::GetRequestedTarget() const
{
    return m_pRequestedTarget;
}

DWORD PoliceTargetSelector::GetRequestedAt() const
{
    return m_dwRequestedAt;
}
} // namespace cpa
