#include "audio/police_pursuit_music.hpp"

namespace cpa
{

SPolicePursuitMusicUpdate CPolicePursuitMusic::Synchronize(
    const SPolicePursuitMusicContext& context)
{
    SPolicePursuitMusicUpdate update{};

    if (!context.m_bRuntimeActive || !context.m_pOperation)
    {
        return Stop();
    }

    const bool bConfirmed =
        context.m_bPursuitConfirmed &&
        context.m_pPursuit &&
        context.m_pTarget;
    if (bConfirmed)
    {
        update.m_pPursuit = context.m_pPursuit;
        update.m_pTarget = context.m_pTarget;
        update.m_bAcquire = !m_bAcquired;
        update.m_bRebind =
            m_bAcquired &&
            (m_pOperation != context.m_pOperation ||
             m_pPursuit != context.m_pPursuit ||
             m_pTarget != context.m_pTarget);
        update.m_bMaintain = true;
        update.m_bPublish = true;
        update.m_bRaceOperation =
            context.m_bRaceOperation;

        m_pOperation = context.m_pOperation;
        m_pPursuit = context.m_pPursuit;
        m_pTarget = context.m_pTarget;
        m_bAcquired = true;
        return update;
    }

    // The first JoinPending must not interrupt ordinary race music. Once a
    // confirmed pursuit acquired the flow, a race objective or an explicit
    // target switch may retain ownership without re-publishing the completed
    // pursuit as active.
    if (m_bAcquired &&
        m_pOperation == context.m_pOperation &&
        (context.m_bKeepBetweenTargets ||
         context.m_bJoinPending))
    {
        update.m_pPursuit = m_pPursuit;
        update.m_pTarget = m_pTarget;
        update.m_bMaintain = true;
        return update;
    }

    return Stop();
}

SPolicePursuitMusicUpdate CPolicePursuitMusic::Stop()
{
    SPolicePursuitMusicUpdate update{};
    update.m_pPursuit = m_pPursuit;
    update.m_pTarget = m_pTarget;
    update.m_bRelease = m_bAcquired;
    Reset();
    return update;
}

void CPolicePursuitMusic::Reset()
{
    m_pOperation = nullptr;
    m_pPursuit = nullptr;
    m_pTarget = nullptr;
    m_bAcquired = false;
}

bool CPolicePursuitMusic::IsAcquired() const
{
    return m_bAcquired;
}

void* CPolicePursuitMusic::GetPursuit() const
{
    return m_pPursuit;
}

void* CPolicePursuitMusic::GetTarget() const
{
    return m_pTarget;
}

} // namespace cpa
