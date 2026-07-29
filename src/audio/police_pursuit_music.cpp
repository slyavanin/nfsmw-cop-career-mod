#include "audio/police_pursuit_music.hpp"

#include <algorithm>
#include <cmath>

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
        const bool bNewContext =
            !m_bAcquired ||
            m_pOperation != context.m_pOperation ||
            m_pPursuit != context.m_pPursuit ||
            m_pTarget != context.m_pTarget;
        update.m_pPursuit = context.m_pPursuit;
        update.m_pTarget = context.m_pTarget;
        update.m_bAcquire = !m_bAcquired;
        update.m_bRebind =
            m_bAcquired &&
            bNewContext;
        update.m_bMaintain = true;
        update.m_bPublish = true;
        update.m_bRaceOperation =
            context.m_bRaceOperation;
        update.m_bControlValid = true;
        update.m_nControl =
            CalculateControl(context, bNewContext);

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
    m_fPreviousDistance = -1.0f;
    m_fSmoothedControl = 0.0f;
}

int CPolicePursuitMusic::CalculateControl(
    const SPolicePursuitMusicContext& context,
    bool bResetSmoothing)
{
    const float distanceSquared =
        std::isfinite(context.m_fDistanceToTargetSquared)
            ? std::max(
                  context.m_fDistanceToTargetSquared,
                  0.0f)
            : 0.0f;
    const float distance = std::sqrt(distanceSquared);
    const float proximity = 1.0f -
        std::clamp(
            (distance - 25.0f) / 155.0f,
            0.0f, 1.0f);
    const float arrest = std::clamp(
        std::isfinite(context.m_fArrestProgress)
            ? context.m_fArrestProgress
            : 0.0f,
        0.0f, 1.0f);
    const float relativeSpeed = std::clamp(
        (context.m_fPoliceSpeed -
         context.m_fTargetSpeed) / 20.0f,
        -1.0f, 1.0f);

    float normalized =
        0.12f +
        proximity * 0.56f +
        arrest * 0.42f +
        relativeSpeed * 0.10f;
    if (!context.m_bTargetInSight)
    {
        normalized *= 0.42f;
    }
    if (m_fPreviousDistance >= 0.0f)
    {
        const float distanceDelta =
            m_fPreviousDistance - distance;
        normalized += std::clamp(
            distanceDelta / 20.0f,
            -0.10f, 0.12f);
    }
    if (context.m_bTargetBusted)
    {
        normalized = 1.0f;
    }
    normalized = std::clamp(normalized, 0.0f, 1.0f);

    if (bResetSmoothing)
    {
        m_fSmoothedControl = normalized;
    }
    else
    {
        constexpr float kResponse = 0.18f;
        m_fSmoothedControl +=
            (normalized - m_fSmoothedControl) *
            kResponse;
    }
    m_fPreviousDistance = distance;
    return static_cast<int>(
        std::clamp(m_fSmoothedControl, 0.0f, 1.0f) *
            127.0f +
        0.5f);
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
