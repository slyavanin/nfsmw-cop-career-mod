#pragma once

#include <cstddef>

#include <cstdint>

namespace cpa
{

enum class EPolicePursuitTransitionReason : std::uint8_t
{
    None,
    RaceCompleted,
    RaceExited
};

enum class EPolicePursuitContinuationState : std::uint8_t
{
    Inactive,
    Observed,
    Suspended,
    Resolving,
    JoinPending
};

struct SPoliceSuspectSnapshot
{
    void* m_pTransientSimable = nullptr;
    void* m_pResolvedSimable = nullptr;
    static constexpr std::size_t kVehicleNameCapacity = 32;
    char m_szVehicleName[kVehicleNameCapacity]{};
    int m_nRaceIndex = -1;
    float m_fPositionX = 0.0f;
    float m_fPositionY = 0.0f;
    float m_fPositionZ = 0.0f;
    bool m_bHasPosition = false;
    bool m_bWasInSight = false;
    bool m_bWasEngaged = false;
};

// Keeps the police player's logical pursuit alive while the game destroys the
// race-scoped AIPursuit, Simable graph and audio activities. Native pointers
// are never treated as owning references and are used only as a same-world
// fast path when the game preserves a racer into Free Roam.
class CPolicePursuitContinuation final
{
public:
    void Reset();

    void Observe(
        void* pSimable,
        const char* szVehicleName,
        int nRaceIndex,
        const float* pPosition,
        bool bInSight,
        bool bEngaged);

    bool Suspend(
        EPolicePursuitTransitionReason reason,
        std::uint32_t nWorldGeneration,
        std::uint32_t dwNow);
    bool BeginResolve(
        std::uint32_t nWorldGeneration,
        std::uint32_t dwNow);
    bool Matches(
        void* pSimable,
        const char* szVehicleName,
        const float* pPosition,
        float fMaximumDistanceSquared) const;
    bool MarkJoinPending(void* pResolvedSimable);
    bool IsJoinedTarget(void* pSimable) const;
    bool HasResolveTimedOut(
        std::uint32_t dwNow,
        std::uint32_t dwTimeout) const;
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
    EPolicePursuitContinuationState m_state =
        EPolicePursuitContinuationState::Inactive;
    EPolicePursuitTransitionReason m_reason =
        EPolicePursuitTransitionReason::None;
    SPoliceSuspectSnapshot m_snapshot;
    std::uint32_t m_nSourceWorldGeneration = 0;
    std::uint32_t m_nResolveWorldGeneration = 0;
    std::uint32_t m_dwResolveStartedAt = 0;
};

} // namespace cpa
