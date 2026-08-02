#include "pursuit/police_pursuit_continuation.hpp"

#include <cstring>

namespace cpa
{

namespace
{

bool HasText(const char* szValue)
{
    return szValue && szValue[0] != '\0';
}

float DistanceSquared(
    const SPoliceSuspectSnapshot& snapshot,
    const float* pPosition)
{
    const float dx = snapshot.m_fPositionX - pPosition[0];
    const float dy = snapshot.m_fPositionY - pPosition[1];
    const float dz = snapshot.m_fPositionZ - pPosition[2];
    return dx * dx + dy * dy + dz * dz;
}

} // namespace

void CPolicePursuitContinuation::Reset()
{
    m_state = EPolicePursuitContinuationState::Inactive;
    m_reason = EPolicePursuitTransitionReason::None;
    m_snapshot = {};
    m_nSourceWorldGeneration = 0;
    m_nResolveWorldGeneration = 0;
    m_dwResolveStartedAt = 0;
}

void CPolicePursuitContinuation::Observe(
    void* pSimable,
    const char* szVehicleName,
    int nRaceIndex,
    const float* pPosition,
    bool bInSight,
    bool bEngaged)
{
    if (!pSimable ||
        m_state == EPolicePursuitContinuationState::Suspended ||
        m_state == EPolicePursuitContinuationState::Resolving ||
        m_state == EPolicePursuitContinuationState::JoinPending)
    {
        return;
    }

    m_snapshot = {};
    m_snapshot.m_pTransientSimable = pSimable;
    m_snapshot.m_nRaceIndex = nRaceIndex;
    m_snapshot.m_bWasInSight = bInSight;
    m_snapshot.m_bWasEngaged = bEngaged;
    if (HasText(szVehicleName))
    {
        std::strncpy(
            m_snapshot.m_szVehicleName,
            szVehicleName,
            sizeof(m_snapshot.m_szVehicleName) - 1u);
    }
    if (pPosition)
    {
        m_snapshot.m_fPositionX = pPosition[0];
        m_snapshot.m_fPositionY = pPosition[1];
        m_snapshot.m_fPositionZ = pPosition[2];
        m_snapshot.m_bHasPosition = true;
    }
    m_state = EPolicePursuitContinuationState::Observed;
}

bool CPolicePursuitContinuation::Suspend(
    EPolicePursuitTransitionReason reason,
    std::uint32_t nWorldGeneration,
    std::uint32_t dwNow)
{
    if (!HasObservedTarget() ||
        reason == EPolicePursuitTransitionReason::None)
    {
        return false;
    }

    m_state = EPolicePursuitContinuationState::Suspended;
    m_reason = reason;
    m_nSourceWorldGeneration = nWorldGeneration;
    m_nResolveWorldGeneration = 0;
    m_dwResolveStartedAt = dwNow;
    m_snapshot.m_pResolvedSimable = nullptr;
    return true;
}

bool CPolicePursuitContinuation::BeginResolve(
    std::uint32_t nWorldGeneration,
    std::uint32_t dwNow)
{
    if (!IsSuspended() ||
        nWorldGeneration == 0 ||
        nWorldGeneration == m_nSourceWorldGeneration)
    {
        return false;
    }

    m_state = EPolicePursuitContinuationState::Resolving;
    m_nResolveWorldGeneration = nWorldGeneration;
    m_dwResolveStartedAt = dwNow;
    m_snapshot.m_pResolvedSimable = nullptr;
    return true;
}

bool CPolicePursuitContinuation::Matches(
    void* pSimable,
    const char* szVehicleName,
    const float* pPosition,
    float fMaximumDistanceSquared) const
{
    if (!IsResolving() || !pSimable)
    {
        return false;
    }
    // Native addresses are recyclable during the race -> Free Roam world
    // transition. Pointer equality is therefore not an identity check here.
    if (!HasText(m_snapshot.m_szVehicleName) ||
        !HasText(szVehicleName) ||
        std::strcmp(
            m_snapshot.m_szVehicleName,
            szVehicleName) != 0)
    {
        return false;
    }
    if (m_snapshot.m_bHasPosition && !pPosition)
    {
        return false;
    }
    if (!m_snapshot.m_bHasPosition)
    {
        return true;
    }
    return DistanceSquared(m_snapshot, pPosition) <=
        fMaximumDistanceSquared;
}

bool CPolicePursuitContinuation::MarkJoinPending(
    void* pResolvedSimable)
{
    if (!IsResolving() || !pResolvedSimable)
    {
        return false;
    }
    m_snapshot.m_pResolvedSimable = pResolvedSimable;
    m_state = EPolicePursuitContinuationState::JoinPending;
    return true;
}

bool CPolicePursuitContinuation::IsJoinedTarget(
    void* pSimable) const
{
    return IsJoinPending() &&
        pSimable &&
        pSimable == m_snapshot.m_pResolvedSimable;
}

bool CPolicePursuitContinuation::HasResolveTimedOut(
    std::uint32_t dwNow,
    std::uint32_t dwTimeout) const
{
    if (!IsResolving() || m_dwResolveStartedAt == 0)
    {
        return false;
    }
    return static_cast<std::int32_t>(
        dwNow - m_dwResolveStartedAt) >=
        static_cast<std::int32_t>(dwTimeout);
}

void CPolicePursuitContinuation::ReturnToResolve()
{
    if (!IsJoinPending())
    {
        return;
    }
    m_snapshot.m_pResolvedSimable = nullptr;
    m_state = EPolicePursuitContinuationState::Resolving;
}

void CPolicePursuitContinuation::Complete()
{
    Reset();
}

bool CPolicePursuitContinuation::HasObservedTarget() const
{
    return m_state != EPolicePursuitContinuationState::Inactive &&
        m_snapshot.m_pTransientSimable != nullptr;
}

bool CPolicePursuitContinuation::IsPending() const
{
    return IsSuspended() || IsResolving() || IsJoinPending();
}

bool CPolicePursuitContinuation::IsSuspended() const
{
    return m_state ==
        EPolicePursuitContinuationState::Suspended;
}

bool CPolicePursuitContinuation::IsResolving() const
{
    return m_state ==
        EPolicePursuitContinuationState::Resolving;
}

bool CPolicePursuitContinuation::IsJoinPending() const
{
    return m_state ==
        EPolicePursuitContinuationState::JoinPending;
}

EPolicePursuitTransitionReason
CPolicePursuitContinuation::GetReason() const
{
    return m_reason;
}

const SPoliceSuspectSnapshot&
CPolicePursuitContinuation::GetSnapshot() const
{
    return m_snapshot;
}

} // namespace cpa
