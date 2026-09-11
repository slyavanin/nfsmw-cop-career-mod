#include "audio/police_pursuit_music.hpp"
#include "core/constants/numeric_constants.hpp"

#include <algorithm>
#include <cmath>

namespace cpa
{
namespace {
constexpr float kCloseDistanceMeters = 25.0f;
constexpr float kProximityRangeMeters = 155.0f;
constexpr float kRelativeSpeedScaleMetersPerSecond = 20.0f;
constexpr float kDistanceTrendScaleMeters = 20.0f;
constexpr float kBaseIntensity = 0.12f;
constexpr float kProximityWeight = 0.56f;
constexpr float kArrestWeight = 0.42f;
constexpr float kRelativeSpeedWeight = 0.10f;
constexpr float kLostSightIntensityScale = 0.42f;
constexpr float kMinimumDistanceTrend = -0.10f;
constexpr float kMaximumDistanceTrend = 0.12f;
constexpr float kMaximumNativeControl = 127.0f;
}  // namespace

contracts::PursuitMusicRequest CPolicePursuitMusic::Synchronize(
    const SPolicePursuitMusicContext& context)
{
    contracts::PursuitMusicRequest update{};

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
        const bool bReacquired =
            !bNewContext &&
            m_bObservationInitialized &&
            (m_bPreviousPursuitInCooldown ||
             !m_bPreviousTargetInSight) &&
            !context.m_bPursuitInCooldown &&
            context.m_bTargetInSight &&
            !context.m_bTargetBusted;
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
        update.m_bRaceWorld = context.m_bRaceWorld;
        update.m_bPursuitInCooldown =
            context.m_bPursuitInCooldown;
        update.m_bTargetInSight =
            context.m_bTargetInSight;
        update.m_bTargetBusted =
            context.m_bTargetBusted;
        update.m_bReacquired = bReacquired;
        update.m_bControlValid = true;
        update.m_nControl =
            CalculateControl(
                context, bNewContext, bReacquired);

        m_pOperation = context.m_pOperation;
        m_pPursuit = context.m_pPursuit;
        m_pTarget = context.m_pTarget;
        m_bAcquired = true;
        m_bObservationInitialized = true;
        m_bPreviousPursuitInCooldown =
            context.m_bPursuitInCooldown;
        m_bPreviousTargetInSight =
            context.m_bTargetInSight;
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

contracts::PursuitMusicRequest CPolicePursuitMusic::Stop()
{
    contracts::PursuitMusicRequest update{};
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
    m_bObservationInitialized = false;
    m_bPreviousPursuitInCooldown = false;
    m_bPreviousTargetInSight = false;
    m_fPreviousDistance = -1.0f;
    m_fSmoothedControl = 0.0f;
}

int CPolicePursuitMusic::CalculateControl(
    const SPolicePursuitMusicContext& context,
    bool bResetSmoothing,
    bool bReacquired)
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
            (distance - kCloseDistanceMeters) / kProximityRangeMeters,
            0.0f, 1.0f);
    const float arrest = std::clamp(
        std::isfinite(context.m_fArrestProgress)
            ? context.m_fArrestProgress
            : 0.0f,
        0.0f, 1.0f);
    const float relativeSpeed = std::clamp(
        (context.m_fPoliceSpeed -
         context.m_fTargetSpeed) / kRelativeSpeedScaleMetersPerSecond,
        -1.0f, 1.0f);

    float normalized =
        kBaseIntensity +
        proximity * kProximityWeight +
        arrest * kArrestWeight +
        relativeSpeed * kRelativeSpeedWeight;
    if (!context.m_bTargetInSight)
    {
        normalized *= kLostSightIntensityScale;
    }
    else if (!context.m_bPursuitInCooldown &&
             !context.m_bTargetBusted)
    {
        // MusicFlow's low values stay within its subdued/lost-target stems.
        // A visible target is a semantic transition, so make both a new
        // target and a reacquisition cross an audible stem boundary even when
        // the offender is still distant.
        constexpr float kVisibleControlFloor = 0.70f;
        constexpr float kVisibleTransitionFloor = 0.82f;
        normalized = std::max(
            normalized,
            bResetSmoothing || bReacquired
                ? kVisibleTransitionFloor
                : kVisibleControlFloor);
    }
    if (m_fPreviousDistance >= 0.0f &&
        !bReacquired)
    {
        const float distanceDelta =
            m_fPreviousDistance - distance;
        normalized += std::clamp(
            distanceDelta / kDistanceTrendScaleMeters,
            kMinimumDistanceTrend, kMaximumDistanceTrend);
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
        // Reacquisition is a state transition, not merely a small change in
        // distance.  Raise the control quickly enough for MusicFlow to leave
        // its low-intensity stems, while retaining a smooth decay when sight
        // is lost again.
        if (bReacquired)
        {
            constexpr float kReacquiredFloor = 0.82f;
            m_fSmoothedControl = std::max(
                m_fSmoothedControl,
                kReacquiredFloor);
        }
        constexpr float kRiseResponse = 0.42f;
        constexpr float kFallResponse = 0.16f;
        const float response =
            normalized > m_fSmoothedControl
                ? kRiseResponse
                : kFallResponse;
        m_fSmoothedControl +=
            (normalized - m_fSmoothedControl) *
            response;
    }
    m_fPreviousDistance = distance;
    return static_cast<int>(
        std::clamp(m_fSmoothedControl, 0.0f, 1.0f) *
            kMaximumNativeControl +
        cpa::numeric::PositiveIntegerRoundingBias);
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
