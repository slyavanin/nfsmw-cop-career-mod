#pragma once

#include "nfs/mw05/types.hpp"

#include "pursuit/types/police_suspect_snapshot.hpp"

#include "pursuit/enums/police_pursuit_continuation_enums.hpp"

#include <cstddef>

#include <cstdint>

namespace cpa
{
// Keeps the police player's logical pursuit alive while the game destroys the
// race-scoped AIPursuit, Simable graph and audio activities. Native pointers
// are never treated as owning references and are used only as a same-world
// fast path when the game preserves a racer into Free Roam.
class CPolicePursuitContinuation final
{
public:
    void Reset();

    void Observe(
        native::ISimable* pSimable,
        const char* szVehicleName,
        int nRaceIndex,
        const float* pPosition,
        bool bInSight,
        bool bEngaged
    );

    bool Suspend(EPolicePursuitTransitionReason reason, std::uint32_t nWorldGeneration, std::uint32_t dwNow);
    bool BeginResolve(std::uint32_t nWorldGeneration, std::uint32_t dwNow, bool allowSameWorld = false);
    bool Matches(
        native::ISimable* pSimable,
        const char* szVehicleName,
        const float* pPosition,
        float fMaximumDistanceSquared
    ) const;
    bool MarkJoinPending(native::ISimable* pResolvedSimable);
    bool IsJoinedTarget(native::ISimable* pSimable) const;
    bool HasResolveTimedOut(std::uint32_t dwNow, std::uint32_t dwTimeout) const;
    void ReturnToResolve();
    void Complete();

    bool HasObservedTarget() const;
    bool IsPending() const;
    bool IsSuspended() const;
    bool IsResolving() const;
    bool IsJoinPending() const;
    EPolicePursuitTransitionReason GetReason() const;
    const SPoliceSuspectSnapshot& GetSnapshot() const;

private:
    EPolicePursuitContinuationState m_state = EPolicePursuitContinuationState::Inactive;
    EPolicePursuitTransitionReason m_reason = EPolicePursuitTransitionReason::None;
    SPoliceSuspectSnapshot m_snapshot;
    std::uint32_t m_nSourceWorldGeneration = 0;
    std::uint32_t m_nResolveWorldGeneration = 0;
    std::uint32_t m_dwResolveStartedAt = 0;
};
} // namespace cpa
