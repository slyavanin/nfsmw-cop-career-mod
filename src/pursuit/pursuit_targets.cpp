#include "platform/sdk.hpp"
#include "pursuit/pursuit_targets.hpp"

namespace cpa
{
void SPolicePursuitDetection::ClearCandidate()
{
    m_pSpeedingCandidate = nullptr;
    m_nCandidateWorldGeneration = 0;
    m_dwCandidateSince = 0;
}

void SPolicePursuitDetection::ClearAcceptedOffender()
{
    m_pAcceptedOffender = nullptr;
    m_nAcceptedWorldGeneration = 0;
}

void SPolicePursuitDetection::ClearObservations()
{
    ClearCandidate();
    ClearAcceptedOffender();
}

void SPolicePursuitDetection::Reset()
{
    ClearObservations();
    m_dwNextRequest = 0;
}

void SPolicePursuitDetection::SelectCandidate(native::ISimable* simable, std::uint32_t generation, DWORD now)
{
    m_pSpeedingCandidate = simable;
    m_nCandidateWorldGeneration = generation;
    m_dwCandidateSince = now;
}

void SPolicePursuitDetection::AcceptOffender(native::ISimable* simable, std::uint32_t generation)
{
    m_pAcceptedOffender = simable;
    m_nAcceptedWorldGeneration = generation;
}

void PursuitTargets::ResetTargets()
{
    ReplaceTargets(nullptr, 0);
    m_pFocusTarget = nullptr;
    m_dwNextRetargetTime = 0;
}

void PursuitTargets::ReplaceTargets(
    const PursuitTarget* targets, int count)
{
    const int targetCount = !targets || count < 0 ? 0 : (count > MAX_TARGETS ? MAX_TARGETS : count);
    for (int i = 0; i < MAX_TARGETS; ++i)
    {
        m_targets[i] = i < targetCount ? targets[i] : PursuitTarget{};
    }
    m_nTargetCount = targetCount;
}

PursuitTarget* PursuitTargets::GetTargets()
{
    return m_targets;
}

int PursuitTargets::GetTargetCount() const
{
    return m_nTargetCount;
}

int& PursuitTargets::GetTargetCount()
{
    return m_nTargetCount;
}

PursuitTarget* PursuitTargets::FindTarget(
    native::ISimable* pSimable)
{
    if (!pSimable)
    {
        return nullptr;
    }
    for (int i = 0; i < m_nTargetCount; ++i)
    {
        if (m_targets[i].vehicle.GetNativeSimable() == pSimable)
        {
            return &m_targets[i];
        }
    }
    return nullptr;
}

const PursuitTarget* PursuitTargets::FindTarget(
    native::ISimable* simable) const
{
    if (!simable)
        return nullptr;
    for (int i = 0; i < m_nTargetCount; ++i)
        if (m_targets[i].vehicle.GetNativeSimable() == simable)
            return &m_targets[i];
    return nullptr;
}

native::ISimable*& PursuitTargets::GetFocusTarget()
{
    return m_pFocusTarget;
}

DWORD& PursuitTargets::GetNextRetargetTime()
{
    return m_dwNextRetargetTime;
}

SPolicePursuitDetection& PursuitTargets::GetDetection()
{
    return m_detection;
}

} // namespace cpa
