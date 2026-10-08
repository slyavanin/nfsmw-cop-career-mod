#include "pursuit/pursuit_targets.hpp"

namespace cpa
{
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

int& PursuitTargets::TargetCount()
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
        if (m_targets[i].vehicle.NativeSimable() == pSimable)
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
        if (m_targets[i].vehicle.NativeSimable() == simable)
            return &m_targets[i];
    return nullptr;
}

native::ISimable*& PursuitTargets::FocusTarget()
{
    return m_pFocusTarget;
}

DWORD& PursuitTargets::NextRetargetTime()
{
    return m_dwNextRetargetTime;
}

SPolicePursuitDetection& PursuitTargets::GetDetection()
{
    return m_detection;
}

} // namespace cpa
