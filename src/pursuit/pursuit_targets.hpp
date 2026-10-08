#pragma once

#include "pursuit/pursuit_target.hpp"
#include <windows.h>

namespace cpa
{
struct SPolicePursuitDetection
{
    native::ISimable* m_pSpeedingCandidate = nullptr;
    std::uint32_t m_nCandidateWorldGeneration = 0;
    DWORD m_dwCandidateSince = 0;
    native::ISimable* m_pAcceptedOffender = nullptr;
    std::uint32_t m_nAcceptedWorldGeneration = 0;
    DWORD m_dwNextRequest = 0;
};

// Observed suspects belong to targeting, independently of player membership.
class PursuitTargets final
{
public:
    static constexpr int MAX_TARGETS = 16;
    void ResetTargets();
    void ReplaceTargets(const PursuitTarget* targets, int count);
    PursuitTarget* GetTargets();
    int GetTargetCount() const;
    int& TargetCount();
    PursuitTarget* FindTarget(native::ISimable* pSimable);
    const PursuitTarget* FindTarget(native::ISimable* simable) const;
    native::ISimable*& FocusTarget();
    DWORD& NextRetargetTime();
    SPolicePursuitDetection& GetDetection();
    const PursuitTarget* GetTargets() const
    {
        return m_targets;
    }
    int TargetCount() const
    {
        return m_nTargetCount;
    }
    native::ISimable* FocusTarget() const
    {
        return m_pFocusTarget;
    }
    const SPolicePursuitDetection& GetDetection() const
    {
        return m_detection;
    }

private:
    PursuitTarget m_targets[MAX_TARGETS]{};
    int m_nTargetCount = 0;
    native::ISimable* m_pFocusTarget = nullptr;
    DWORD m_dwNextRetargetTime = 0;
    SPolicePursuitDetection m_detection;
};
} // namespace cpa
